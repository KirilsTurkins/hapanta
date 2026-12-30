package app

import (
	"bytes"
	"compress/flate"
	"crypto/ed25519"
	"crypto/sha256"
	"crypto/sha512"
	"crypto/x509"
	"crypto/x509/pkix"
	"encoding/asn1"
	"encoding/base64"
	"encoding/xml"
	"fmt"
	"hash/adler32"
	"hash/crc32"
	"hash/crc64"
	"io"
	"math/big"
	"net/url"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

// Compare a split at a non-block boundary with independent standard Go
// implementations. Use the BLAKE3 project's input pattern and test vector.
func TestInfrastructureDigests(t *testing.T) {
	env := installed(t)
	raw := make([]byte, 2049)
	for i := range raw {
		raw[i] = byte(i % 251)
	}
	if err := os.WriteFile(filepath.Join(env.work, "stream.bin"), raw, 0600); err != nil {
		t.Fatal(err)
	}
	var cases strings.Builder
	fmt.Fprintf(&cases, "data ← (std.bytes.Unhex \"%x\").bytes\n", raw)
	cases.WriteString(`Check spec ←
    bytes ← spec.n ↑ data
    ⟨state: initial⟩ ↞ std.bytes.hash.Start spec.name
    cut ← spec.n ⌊ 55
    prefix ← initial std.bytes.hash.Feed cut ↑ bytes
    end ← prefix std.bytes.hash.Feed cut ↓ bytes
    spec.hex ≢ std.bytes.Hex std.bytes.hash.Finish end : false
    spec.name ∊ "sha256"‿"sha512"‿"blake2b"‿"crc32"‿"crc32c"‿"crc64" : spec.hex ≡ std.bytes.Hex (spec.name std.bytes.hash.Sum bytes).digest
    true

`)
	count := 0
	check := func(name string, n int, digest string) {
		count++
		fmt.Fprintf(&cases, "\"%s over %d bytes\" ⊨\n    Check ⟨name: %q, n: %d, hex: %q⟩\n\n", name, n, name, n, digest)
	}
	for _, n := range []int{0, 56, 64, 112, 128, 135, 136, 137} {
		b := raw[:n]
		check("sha256", n, fmt.Sprintf("%x", sha256.Sum256(b)))
		check("sha384", n, fmt.Sprintf("%x", sha512.Sum384(b)))
		check("sha512", n, fmt.Sprintf("%x", sha512.Sum512(b)))
	}
	// Fixed hashlib vectors keep the integration suite compatible with Go 1.22.
	check("sha3-256", 0, "a7ffc6f8bf1ed76651c14756a061d662f580ff4de43b49fa82d80a4b80f8434a")
	check("sha3-256", 135, "fded8fd9d6551c601eeb3b7c6bc5e5cfd8aad1d015b7e9aaa9c9b9475231d5e2")
	check("sha3-256", 136, "cf3ccff92480a29160c2d38317c430e14749bfee1788106957dfe73f8c4930e5")
	check("sha3-256", 137, "ce9d7dc90913ee5d92745019479a5352c6d6279bef18ed07dc0a83ee8084daca")
	check("sha3-256", 272, "b7ccd55b6c2c3fa144c9e0624059294975a348b02f321abe289701d3012f7794")
	check("blake2s", 0, "69217a3079908094e11121d042354a7c1f55b6482ca1a51e1b250dfd1ed0eef9")
	check("blake2s", 64, "56f34e8b96557e90c1f24b52d0c89d51086acf1b00f634cf1dde9233b8eaaa3e")
	check("blake2s", 65, "1b53ee94aaf34e4b159d48de352c7f0661d0a40edff95a0b1639b4090e974472")
	check("blake2s", 129, "5bd169e67c82c2c2e98ef7008bdf261f2ddf30b1c00f9e7f275bb3e8a28dc9a2")
	// Rate, stripe and final-block boundaries for the wider variants.
	check("sha3-224", 0, "6b4e03423667dbb73b6e15454f0eb1abd4597f9a1b078e3f5b5a6bc7")
	check("sha3-224", 143, "64d0e8a1be3cf30ef6727b30a6e428f7f068d44634c943d277ad8e7f")
	check("sha3-224", 144, "5be75e6a08f19913a1d8036c056cc4556b98dc90aeca3f2a0664dedc")
	check("sha3-224", 145, "90b861ac1b1598459ad8337afa9933ce2f1a6f972c57daf8fc2737e4")
	check("sha3-224", 289, "94030cc380f90034f5bf5d2e10c7e9d939152a9e5eecf5534af22948")
	check("sha3-384", 0, "0c63a75b845e4f7d01107d852e4c2485c51a50aaaa94fc61995e71bbee983a2ac3713831264adb47fb6bd1e058d5f004")
	check("sha3-384", 103, "1f91ee551ad18f268876d1fc262f137fe196580216c5193819a95ec5222537d2a658dd129c3d8080e65ec7460f1f4704")
	check("sha3-384", 104, "5b8d0d5cf8b41be507be8fcbfcbdbac3a28eb368d430fed6780aaa78a93a8da4a6c50485949ca344f228be91a96005a3")
	check("sha3-384", 105, "4a2f0a8f2f1f4cc4605cc2537e0be28cf8b465c30f0a54b494a7128ec54ee4e85706b5e47a5697344d15cbf85680cd40")
	check("sha3-384", 209, "4a40dd56c8a2efb2e3de6f05fc8fe00df8af8869a66aff4fe734f9a6cb0db930d547fc0f3f213f6b8a172db13b15ec5c")
	check("sha3-512", 0, "a69f73cca23a9ac5c8b567dc185a756e97c982164fe25859e0d1dcc1475c80a615b2123af1f5f94c11e3e9402c3ac558f500199d95b6d3e301758586281dcd26")
	check("sha3-512", 71, "3ccc850d53a1287af7b4560b2ef0d43eb5d9a80d62a0e9cf1dbc040135921104d4395168e90bfc871773ebb34bca1bd67056e1cc7dc7a48ff7c3167d389f117c")
	check("sha3-512", 72, "5d63f2bbe971a983ac6847480106e4e1264ee3a0befd79954914e1d86e795b2e18238f12fc5e46cb9cc78efdec610a93647cc04e1c23d8caaa6a58c21dd26c07")
	check("sha3-512", 73, "921d9b7b2b0f3066a1646dbb058c979cb3925dec0f8c269faaa7f9648e73465ae55ec527257d5d5e1cfdbf5d6799bea1004b6186f5108c74e3b92fe924166558")
	check("sha3-512", 145, "1abec62dce93a6775cd2ec0098d7264676a21e644c7c1b80580c305cfde31b7d5848c63af4d0e7cfeda2e5076a32dbd632665fbb1e7f06651b2ed4d7341ac844")
	check("blake2b", 0, "786a02f742015903c6c6fd852552d272912f4740e15847618a86e217f71f5419d25e1031afee585313896444934eb04b903a685b1448b755d56f701afe9be2ce")
	check("blake2b", 127, "b6292669ccd38d5f01caae96ba272c76a879a45743afa0725d83b9ebb26665b731f1848c52f11972b6644f554c064fa90780dbbbf3a89d4fc31f67df3e5857ef")
	check("blake2b", 128, "2319e3789c47e2daa5fe807f61bec2a1a6537fa03f19ff32e87eecbfd64b7e0e8ccff439ac333b040f19b0c4ddd11a61e24ac1fe0f10a039806c5dcc0da3d115")
	check("blake2b", 129, "f59711d44a031d5f97a9413c065d1e614c417ede998590325f49bad2fd444d3e4418be19aec4e11449ac1a57207898bc57d76a1bcf3566292c20c683a5c4648f")
	check("blake2b", 257, "9ca40e2ddee9436dbbd08efc65dbaf4870059f5eb3d76efd20241ae5bf13c60f250b882ea5c564838257a3fc95c496819ace2c6490b55b268535208dfc31822c")
	check("xxh64", 0, "ef46db3751d8e999")
	check("xxh64", 1, "e934a84adb052768")
	check("xxh64", 7, "14cc643f630c72d2")
	check("xxh64", 8, "884a173614b81b8d")
	check("xxh64", 15, "a948f5f0f6abac2d")
	check("xxh64", 16, "44b6ef2fb84169f7")
	check("xxh64", 31, "c346d2b59b4d8ee1")
	check("xxh64", 32, "cbf59c5116ff32b4")
	check("xxh64", 33, "0c535d1acafb8ead")
	check("xxh64", 63, "e26aa9e2a95f8e4f")
	check("xxh64", 64, "f7c67301db6713f0")
	check("xxh64", 65, "c31eb63b2ae4465b")
	check("xxh64", 2049, "27858160679416ba")
	for _, n := range []int{0, 1, 2, 7, 8, 55, 56, 137, 255, 256, 257, 2049} {
		check("crc32", n, fmt.Sprintf("%08x", crc32.ChecksumIEEE(raw[:n])))
		check("crc32c", n, fmt.Sprintf("%08x", crc32.Checksum(raw[:n], crc32.MakeTable(crc32.Castagnoli))))
		check("crc64", n, fmt.Sprintf("%016x", crc64.Checksum(raw[:n], crc64.MakeTable(crc64.ECMA))))
	}
	// Cross the four-byte bulk update boundary from both directions.
	// An empty feed in the middle must preserve a noninitial seed.
	cases.WriteString(`Split spec ←
    ⟨state: initial⟩ ↞ std.bytes.hash.Start "crc32"
    bytes ← spec.n ↑ data
    prefix ← initial std.bytes.hash.Feed spec.cut ↑ bytes
    keep ← prefix std.bytes.hash.Feed b""
    final ← keep std.bytes.hash.Feed spec.cut ↓ bytes
    spec.hex ≡ std.bytes.Hex std.bytes.hash.Finish final

`)
	for _, n := range []int{0, 1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 65} {
		want := crc32.ChecksumIEEE(raw[:n])
		for cut := 0; cut <= n; cut++ {
			count++
			fmt.Fprintf(&cases, "\"CRC-32 over %d bytes split at %d\" ⊨\n    Split ⟨n: %d, cut: %d, hex: \"%08x\"⟩\n\n", n, cut, n, cut, want)
		}
	}
	check("adler32", 137, fmt.Sprintf("%08x", adler32.Checksum(raw[:137])))
	// https://github.com/BLAKE3-team/BLAKE3/blob/master/test_vectors/test_vectors.json
	check("blake3", 2049, "5f4d72f40d7a5f82b15ca2b2e44b1de3c2ef86c426c95c1af0b6879522563030")
	path := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, path, count, mode...)
	}
	for i, mode := range bothModes {
		flags := append([]string{"--grant", "files=read:" + env.work, "--grant", "stdout"}, mode...)
		exe := env.build(t, "library/tests/fixtures/system/hash-file.hap", fmt.Sprintf("hash%d", i), flags...)
		env.success(t, exe, "", fmt.Sprintf("%x", sha256.Sum256(raw)))
	}
	t.Logf("verified %d digest cases and whole-file hashing in each mode", count)
}

func TestEnrollmentAndRedirect(t *testing.T) {
	env := installed(t)
	key := ed25519.NewKeyFromSeed([]byte("01234567890123456789012345678901"))
	cert := &x509.Certificate{SerialNumber: big.NewInt(1), Subject: pkix.Name{CommonName: "example.test"}, NotBefore: time.Unix(100, 0), NotAfter: time.Unix(1000, 0)}
	der, err := x509.CreateCertificate(nil, cert, cert, key.Public(), key)
	if err != nil {
		t.Fatal(err)
	}
	// A degenerate CMS SignedData contains certificates and no signers.
	wrap := func(tag int, body []byte) []byte {
		der, err := asn1.Marshal(asn1.RawValue{Class: tag >> 6, Tag: tag & 31, IsCompound: true, Bytes: body})
		if err != nil {
			t.Fatal(err)
		}
		return der
	}
	signedOID, _ := asn1.Marshal(asn1.ObjectIdentifier{1, 2, 840, 113549, 1, 7, 2})
	dataOID, _ := asn1.Marshal(asn1.ObjectIdentifier{1, 2, 840, 113549, 1, 7, 1})
	signed := bytes.Join([][]byte{{2, 1, 1, 49, 0}, wrap(48, dataOID), wrap(160, der), {49, 0}}, nil)
	cms := wrap(48, append(signedOID, wrap(160, wrap(48, signed))...))
	path := env.write(t, fmt.Sprintf(`"Renewal is due exactly at the start of the window" ⊨
    cert ← (std.bytes.Unhex "%x").bytes
    a ← cert std.crypto.est.Renewal ⟨before: 100, now: 899⟩
    b ← cert std.crypto.est.Renewal ⟨before: 100, now: 900⟩
    ¬ a.renewal.due
    b.renewal.due
    body ← b"%s"
    key ← (std.bytes.Unhex "%x").bytes
    (key std.crypto.est.Response body).candidate ≡ cert
    ("invalid" ⍙ (⌽ key) std.crypto.est.Response body).exists
`, der, base64.StdEncoding.EncodeToString(cms), key.Public().(ed25519.PublicKey)))
	for _, mode := range bothModes {
		env.test(t, path, 1, mode...)
		out := env.compiler(t, append([]string{"run", "library/tests/fixtures/security/enrollment.hap", "--grant", "stdout", "--grant", "entropy"}, mode...)...)
		lines := strings.Split(strings.TrimSpace(out), "\n")
		if len(lines) != 2 {
			t.Fatalf("expected CSR and URL, got %q", out)
		}
		data, err := base64.StdEncoding.DecodeString(lines[0])
		if err != nil {
			t.Fatal(err)
		}
		req, err := x509.ParseCertificateRequest(data)
		if err != nil {
			t.Fatal(err)
		}
		if req.CheckSignature() != nil || req.Subject.CommonName != "example.test" || !bytes.Equal(req.PublicKey.(ed25519.PublicKey), key.Public().(ed25519.PublicKey)) {
			t.Fatal("incorrect PKCS #10 request")
		}
		u, err := url.Parse(lines[1])
		if err != nil || u.Host != "id.test" || u.Query().Get("RelayState") != "a&b" {
			t.Fatalf("redirect: %q", lines[1])
		}
		compressed, err := base64.StdEncoding.DecodeString(u.Query().Get("SAMLRequest"))
		if err != nil {
			t.Fatal(err)
		}
		reader := flate.NewReader(bytes.NewReader(compressed))
		body, err := io.ReadAll(reader)
		reader.Close()
		if err != nil {
			t.Fatal(err)
		}
		var request struct {
			XMLName xml.Name
			Issuer  string
			Version string `xml:",attr"`
		}
		if err = xml.Unmarshal(body, &request); err != nil || request.XMLName.Local != "AuthnRequest" || request.XMLName.Space != "urn:oasis:names:tc:SAML:2.0:protocol" || request.Issuer != "A&B" || request.Version != "2.0" {
			t.Fatalf("AuthnRequest: %s (%v)", body, err)
		}
	}
}

// A fresh process must find earlier receipts, skip their callbacks, and
// never see a staged job from a rolled-back step.
func TestWorkflowRecovery(t *testing.T) {
	env := installed(t)
	for i, mode := range bothModes {
		db := filepath.Join(env.work, fmt.Sprintf("orders%d.hapdb", i))
		flags := append([]string{"--grant", "argv", "--grant", "database=" + db, "--grant", "operator=" + db, "--grant", "migrate=" + db}, mode...)
		exe := env.build(t, "library/tests/cases/application/transactions.hap", fmt.Sprintf("orders%d", i), flags...)
		for _, phase := range []string{"initialize", "interrupt", "resume", "replay"} {
			env.invoke(t, exe, "", 0, phase)
		}
	}
}

// Compare named fields and a stepped day against independent civil dates.
func TestCivilSchedule(t *testing.T) {
	env := installed(t)
	var cases strings.Builder
	cases.WriteString(`
cron ← (std.app.schedule.Cron "15 9 */2 FEB-MAR mon-fri").schedule
Next start ←
    t ← ⟨date: start, hour: 9, minute: 15⟩
    (cron std.app.schedule.Next ⟨after: t, days: 366⟩).next.date
`)
	date := func(day time.Time) string {
		return fmt.Sprintf("⟨year: %d, month: %d, day: %d⟩", day.Year(), day.Month(), day.Day())
	}
	count := 0
	for _, year := range []int{1900, 2000, 2024, 2100} {
		for _, month := range []time.Month{time.January, time.February, time.March} {
			start := time.Date(year, month+1, 0, 9, 15, 0, 0, time.UTC)
			day := start
			for {
				day = day.AddDate(0, 0, 1)
				if (day.Month() == time.February || day.Month() == time.March) &&
					day.Day()%2 == 1 && day.Weekday() >= time.Monday && day.Weekday() <= time.Friday {
					break
				}
			}
			count++
			fmt.Fprintf(&cases, "\n\"After %s\" ⊨\n    %s ≡ Next %s\n", start.Format("2006-01-02"), date(day), date(start))
		}
	}
	file := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, file, count, mode...)
	}
}
