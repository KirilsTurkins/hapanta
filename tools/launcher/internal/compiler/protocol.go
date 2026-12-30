// Package compiler supervises the private C++ finalizer. It never runs
// the application, reparses HIR or chooses instructions for the target.
package compiler

import (
	"bytes"
	"crypto/sha256"
	"encoding/binary"
	"encoding/hex"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"unicode/utf8"

	"hapanta.local/checks/tools/launcher/support"
)

const (
	Worker         = "hapanta-finalize.exe"
	Application    = "application.hir"
	Support        = "platform.hps"
	Candidate      = "candidate.exe"
	Notice         = "NOTICE.txt"
	MaxImage       = 256 << 20
	MaxNotices     = (4 << 20) + (256 << 10)
	Protocol       = 2
	contractHeader = 44
)

type Inputs struct {
	Graph, Platform, Worker [32]byte
	Development, Managed    bool
}

type Manifest struct {
	Format, Graph, Language, Providers                  int
	Producer, Edition, ID, Version, Identity, Publisher string
	Entry, Outbox                                       bool
	Required, Optional, External                        []string
	Sites, Slots, Links, NoticeBytes                    int
	Modules                                             []struct{ Module, Version, Digest string }
	Resources                                           []struct {
		Name, Digest string
		Size         int
	}
}

// BuildCost describes the compiler process for one generation. It is
// informational only, never an input to eligibility or identity checks.
type BuildCost struct {
	AdmissionNS, SupportNS, MachineNS uint64
	CompileNS, LinkNS, OutputNS       uint64
	PeakWorkingSet                    uint64
}

type Result struct {
	Protocol                                        int
	Managed                                         bool
	Device, ExtendedDevice                          uint32
	Identity, Profile, SHA256, Instructions, Notice string
	Compiler, Graph, Support                        string
	Bytes, Code, Contract                           int64
	Affinity                                        uint64
	L1, L2, L3                                      uint32
	AVX, AVX2, AVX512F, AVX512VL, FMA, POPCNT       bool
	Imports                                         []string
	Build                                           BuildCost
}

func (in Inputs) request(build bool, grants map[string]string) ([]byte, error) {
	if len(grants) > 64 || (!build && len(grants) != 0) {
		return nil, errors.New("invalid number of local approvals")
	}
	var buf bytes.Buffer
	u32 := func(n int) { _ = binary.Write(&buf, binary.LittleEndian, uint32(n)) }
	boolean := func(v bool) {
		if v {
			u32(1)
		} else {
			u32(0)
		}
	}
	buf.WriteString("HPW2")
	boolean(build)
	boolean(in.Development)
	boolean(in.Managed)
	buf.Write(in.Graph[:])
	buf.Write(in.Platform[:])
	u32(len(grants))
	roles := make([]string, 0, len(grants))
	for role := range grants {
		roles = append(roles, role)
	}
	sort.Strings(roles)
	for _, role := range roles {
		cfg := grants[role]
		if len(role) == 0 || len(role) > 32 || len(cfg) > 32768 || !utf8.ValidString(role) || !utf8.ValidString(cfg) ||
			strings.ContainsRune(role, 0) || strings.ContainsRune(cfg, 0) {
			return nil, errors.New("malformed local approval")
		}
		u32(len(role))
		buf.WriteString(role)
		u32(len(cfg))
		buf.WriteString(cfg)
	}
	if buf.Len() > 1<<20 {
		return nil, errors.New("too many approval bytes")
	}
	return buf.Bytes(), nil
}

func validDigest(text string) bool {
	d, err := hex.DecodeString(text)
	return err == nil && len(d) == sha256.Size && hex.EncodeToString(d) == text
}

func (m Manifest) validate(development bool) error {
	if m.Format != 2 || m.Graph != 3 || m.Language < 1 || m.Providers != 1 || !validDigest(m.Identity) || !validDigest(m.Edition) ||
		len(m.External) != 0 || len(m.Modules) == 0 || len(m.Modules) > 4096 || len(m.ID) == 0 || len(m.Version) == 0 ||
		m.NoticeBytes < 1 || m.NoticeBytes > MaxNotices || (!validDigest(m.Publisher) && (!development || m.Publisher != "")) {
		return errors.New("invalid or untrusted application description")
	}
	return nil
}

// Validate each output as a bounded ordinary file, including its type,
// size and digest. No path supplied by a worker is opened.
func VerifyFile(path, want string, size int64) error {
	if !validDigest(want) || size <= 0 || size > MaxImage {
		return errors.New("invalid component descriptor")
	}
	before, err := os.Lstat(path)
	if err != nil {
		return err
	}
	if !before.Mode().IsRegular() || before.Size() != size {
		return fmt.Errorf("%s is not the expected file", filepath.Base(path))
	}
	f, err := os.Open(path)
	if err != nil {
		return err
	}
	defer f.Close()
	after, err := f.Stat()
	if err != nil || !os.SameFile(before, after) {
		return errors.New("component changed when opened")
	}
	h := sha256.New()
	n, err := io.Copy(h, io.LimitReader(f, size+1))
	if err != nil || n != size || hex.EncodeToString(h.Sum(nil)) != want {
		return fmt.Errorf("component integrity failure for %s", filepath.Base(path))
	}
	return nil
}
func (r Result) Validate(root string, m Manifest) error {
	if r.Protocol != Protocol || m.Identity != r.Identity || r.Affinity == 0 || r.Code <= 0 || r.Code >= r.Bytes || r.Contract <= 0 || r.Contract >= r.Bytes-contractHeader ||
		!validDigest(r.Instructions) || len(r.Imports) == 0 || len(r.Imports) > 256 {
		return errors.New("incomplete local generation record")
	}
	if !support.Known[r.Profile] {
		return errors.New("unknown platform profile")
	}
	if err := VerifyFile(filepath.Join(root, Candidate), r.SHA256, r.Bytes); err != nil {
		return err
	}
	if !validDigest(r.Compiler) || !validDigest(r.Graph) || !validDigest(r.Support) {
		return errors.New("missing toolchain identity")
	}
	return VerifyFile(filepath.Join(root, Notice), r.Notice, int64(m.NoticeBytes))
}
