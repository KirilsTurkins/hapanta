package compiler

import (
	"bytes"
	"context"
	"encoding/binary"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"syscall"

	"hapanta.local/checks/tools/launcher/internal/platform"
)

type limited struct {
	buf bytes.Buffer
	max int
}

func (w *limited) Write(b []byte) (int, error) {
	if len(b) > w.max-w.buf.Len() {
		return 0, errors.New("oversized compiler response")
	}
	return w.buf.Write(b)
}

func (in Inputs) call(ctx context.Context, root string, build bool, grants map[string]string, reply any) error {
	body, err := in.request(build, grants)
	if err != nil {
		return err
	}
	return exchange(ctx, root, body, reply)
}

func exchange(ctx context.Context, root string, body []byte, reply any) error {
	if !filepath.IsAbs(root) {
		return errors.New("worker requires an absolute staging path")
	}
	cmd := exec.Command(filepath.Join(root, Worker), "--finalize-v2")
	cmd.Dir = root
	cmd.SysProcAttr = &syscall.SysProcAttr{HideWindow: true}
	// Avoid inheriting application secrets, custom search paths and
	// developer toolchain settings from the caller.
	system := filepath.Dir(platform.System)
	cmd.Env = []string{"SystemRoot=" + system, "WINDIR=" + system, "PATH=" + platform.System,
		"TMP=" + root, "TEMP=" + root}
	// A publisher cannot select hardware. Preserve the visibility policy
	// of the destination process without forwarding unrelated settings.
	for _, name := range []string{"HAPANTA_GPU", "CUDA_VISIBLE_DEVICES", "ZE_AFFINITY_MASK"} {
		if value, ok := os.LookupEnv(name); ok {
			cmd.Env = append(cmd.Env, name+"="+value)
		}
	}
	out, diagnostic := limited{max: 8 << 20}, limited{max: 32 << 10}
	cmd.Stdout = &out
	cmd.Stderr = &diagnostic
	if err := supervise(ctx, cmd, body); err != nil {
		if ctx.Err() != nil {
			return ctx.Err()
		}
		return fmt.Errorf("local compiler failed (%w) %s", err, bytes.TrimSpace(diagnostic.buf.Bytes()))
	}
	if diagnostic.buf.Len() != 0 {
		return errors.New("unexpected diagnostics from local compiler")
	}
	dec := json.NewDecoder(&out.buf)
	dec.DisallowUnknownFields()
	if err := dec.Decode(reply); err != nil {
		return fmt.Errorf("invalid compiler response: %w", err)
	}
	if dec.Decode(new(any)) != io.EOF {
		return errors.New("trailing compiler response")
	}
	return nil
}
func (in Inputs) Inspect(ctx context.Context, root string) (Manifest, error) {
	var m Manifest
	if err := in.call(ctx, root, false, nil, &m); err != nil {
		return Manifest{}, err
	}
	return m, m.validate(in.Development)
}
func (in Inputs) Build(ctx context.Context, root string, m Manifest, grants map[string]string) (Result, error) {
	var result Result
	if err := in.call(ctx, root, true, grants, &result); err != nil {
		return Result{}, err
	}
	if result.Managed != in.Managed {
		return Result{}, errors.New("incorrect startup policy in local generation")
	}
	// Record the identity of the actual staged bytes independently
	// of the compiler report.
	result.Compiler = fmt.Sprintf("%x", in.Worker)
	result.Graph = fmt.Sprintf("%x", in.Graph)
	result.Support = fmt.Sprintf("%x", in.Platform)
	return result, result.Validate(root, m)
}

// Eligible runs the startup guard against the exact descriptor in a
// previously verified image. Paths and executable bytes never go to
// the worker. A rollback thus observes the same checks as a fresh build.
func Eligible(ctx context.Context, root, path string, r Result) error {
	if err := VerifyFile(path, r.SHA256, r.Bytes); err != nil {
		return err
	}
	if r.Contract <= 0 || r.Contract >= r.Bytes-contractHeader {
		return errors.New("missing startup descriptor")
	}
	file, err := os.Open(path)
	if err != nil {
		return err
	}
	defer file.Close()
	var header [contractHeader]byte
	if _, err := file.ReadAt(header[:], r.Contract); err != nil {
		return err
	}
	if string(header[:4]) != "HAP7" || header[4] != 1 && header[4] != 2 || (header[4] == 2) != r.Managed {
		return errors.New("incorrect local startup descriptor")
	}
	if binary.LittleEndian.Uint32(header[36:]) != r.Device || binary.LittleEndian.Uint32(header[40:]) != r.ExtendedDevice {
		return errors.New("inconsistent GPU target in local startup descriptor")
	}
	size := int64(binary.LittleEndian.Uint32(header[16:]))
	if size < 1 || size > 4096 || size > r.Bytes-r.Contract-contractHeader {
		return errors.New("invalid machine receipt")
	}
	request := make([]byte, 12+contractHeader+size)
	copy(request, "HPW2")
	binary.LittleEndian.PutUint32(request[4:], 2)
	binary.LittleEndian.PutUint32(request[8:], uint32(contractHeader+size))
	copy(request[12:], header[:])
	if _, err := file.ReadAt(request[12+contractHeader:], r.Contract+contractHeader); err != nil {
		return err
	}
	var answer struct{ Eligible bool }
	if err := exchange(ctx, root, request, &answer); err != nil {
		return err
	}
	if !answer.Eligible {
		return errors.New("the local installation needs repair")
	}
	return nil
}
