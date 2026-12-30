package app

import (
	"bufio"
	"bytes"
	"encoding/base64"
	"encoding/hex"
	"io"
	"mime"
	"mime/multipart"
	"mime/quotedprintable"
	"net/mail"
	"net/textproto"
	"strings"
	"testing"
)

// Use independent standard-library readers for each layer, then reverse roles.
func TestStandardMessagingInterop(t *testing.T) {
	env := installed(t)
	exe := env.build(t, "library/tests/fixtures/messaging/mail.hap", "mail", "--grant", "stdout", "--grant", "argv")
	out, stderr := env.invoke(t, exe, "", 0)
	wire, err := hex.DecodeString(strings.TrimSpace(out))
	if err != nil || stderr != "" {
		t.Fatalf("SMTP data %v, stderr %q", err, stderr)
	}
	reader := textproto.NewReader(bufio.NewReader(bytes.NewReader(wire)))
	message, err := mail.ReadMessage(reader.DotReader())
	if err != nil {
		t.Fatal(err)
	}
	subject, err := new(mime.WordDecoder).DecodeHeader(message.Header.Get("Subject"))
	if err != nil || subject != "Résumé ✓" {
		t.Fatalf("subject %q, error %v", subject, err)
	}
	media, params, err := mime.ParseMediaType(message.Header.Get("Content-Type"))
	if err != nil || media != "multipart/mixed" {
		t.Fatalf("media %q, error %v", media, err)
	}
	parts := multipart.NewReader(message.Body, params["boundary"])
	first, err := parts.NextPart()
	if err != nil {
		t.Fatal(err)
	}
	body, err := io.ReadAll(first)
	if err != nil || string(body) != ".hello ✓" {
		t.Fatalf("text part %q, error %v", body, err)
	}
	second, err := parts.NextPart()
	if err != nil {
		t.Fatal(err)
	}
	name := second.FileName()
	raw, err := io.ReadAll(base64.NewDecoder(base64.StdEncoding, second))
	if err != nil || len(raw) != 256 || name != "café.bin" {
		t.Fatalf("attachment %q, size %d, error %v", name, len(raw), err)
	}
	for i, c := range raw {
		if int(c) != i {
			t.Fatalf("unexpected byte %d at %d", c, i)
		}
	}
	if _, err := parts.NextPart(); err != io.EOF {
		t.Fatalf("expected closing boundary, got %v", err)
	}
	var sample bytes.Buffer
	sample.WriteString("Date: Fri, 21 Nov 1997 09:55:06 -0600\r\nFrom: a@example.org\r\nSubject: ")
	sample.WriteString(mime.QEncoding.Encode("utf-8", "Grüße am Abend"))
	sample.WriteString("\r\nMIME-Version: 1.0\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Transfer-Encoding: quoted-printable\r\n\r\n")
	w := quotedprintable.NewWriter(&sample)
	if _, err := io.WriteString(w, "東京"); err != nil {
		t.Fatal(err)
	}
	if err := w.Close(); err != nil {
		t.Fatal(err)
	}
	reply, stderr := env.invoke(t, exe, "", 0, hex.EncodeToString(sample.Bytes()))
	if strings.TrimSpace(reply) != "Grüße am Abend / 東京" || stderr != "" {
		t.Fatalf("decoded %q, stderr %q", reply, stderr)
	}
}
