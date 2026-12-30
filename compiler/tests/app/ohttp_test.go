package app

import (
	"strings"
	"testing"
)

func ohttpClient(t *testing.T) string {
	t.Helper()
	return installed(t).build(t, "library/tests/fixtures/web/ohttp.hap", "ohttp", "--grant", "entropy", "--grant", "argv", "--grant", "stdin", "--grant", "stdout")
}

func TestStandardOHTTP(t *testing.T) {
	out, err := installed(t).invoke(t, ohttpClient(t), "", 0)
	if strings.TrimSpace(out) != "ok" || err != "" {
		t.Fatalf("OHTTP exchange %q, stderr %q", out, err)
	}
}
