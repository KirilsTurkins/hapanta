package app

import (
	"fmt"
	"path/filepath"
	"slices"
	"strings"
	"testing"
)

// Check every line against the installed declarations and guard against
// accidental over-reporting of unrelated methods in the same module.
func TestBindingReport(t *testing.T) {
	declarations := map[string]string{}
	providers := map[string]string{}
	for _, line := range strings.Split(strings.TrimSpace(run(t, "standard")), "\n") {
		fields := strings.Fields(line)
		declarations[fields[0]] = fields[5]
		file, _, _ := strings.Cut(fields[6], ":")
		stem := strings.TrimSuffix(filepath.Base(file), ".hap")
		providers[fields[0]] = "native." + stem + fields[0][strings.LastIndexByte(fields[0], '.'):]

	}
	lines := strings.Split(strings.TrimSpace(run(t, "standard", "--bindings")), "\n")
	total := len(declarations)
	if len(lines) != total+1 {
		t.Fatalf("expected %d declarations, got %d lines", total, len(lines))
	}
	direct, indirect := 0, 0
	bindings := make(map[string]string, total)
	for _, line := range lines[:total] {
		fields := strings.Fields(line)
		if len(fields) < 2 || fields[1] != declarations[fields[0]] {
			t.Fatalf("unexpected binding %q", line)
		}
		delete(declarations, fields[0])
		bindings[fields[0]] = strings.Join(fields[1:], " ")
		calls := fields[2:]
		if !slices.IsSorted(calls) || len(slices.Compact(calls)) != len(calls) {
			t.Fatalf("duplicates or unsorted calls in %q", line)
		}
		for _, call := range calls {
			if !strings.HasPrefix(call, "native.") {
				t.Fatalf("unexpected provider in %q", line)
			}
		}
		if fields[1] == "native" {
			direct++
			if len(calls) != 1 || calls[0] != providers[fields[0]] {
				t.Fatalf("native entry %q", line)
			}
		} else if len(calls) > 0 {
			indirect++
		}
	}
	summary := fmt.Sprintf("members=%d  Hapanta=%d  without-bindings=%d  via-bindings=%d  direct-native=%d", total, total-direct, total-direct-indirect, indirect, direct)
	if lines[total] != summary {
		t.Fatalf("got %q, want %q", lines[total], summary)
	}
	t.Log(summary)

	// Work on values and borrowed readers must not acquire independent
	// host operations. File helpers reuse exactly the provider of their scope.
	for _, name := range []string{
		"std.web.site.Screen", "std.web.api.Prepare", "std.web.api.OpenApi", "std.web.api.Describe", "std.web.api.Group", "std.web.api.Call",
		"std.web.api.Validate", "std.web.form.Bind", "std.web.form.Length", "std.ui.Validated", "std.ui.Pager",
		"std.http.Date", "std.http.v1.ParseRequest", "std.http.cache.Store", "std.http.cookie.Store",
		"std.http.v2.Receive", "std.http.hpack.Decode", "std.http.v3.Receive", "std.http.qpack.Encode",
		"std.http.multipart.Parse", "std.http.structured.Parse", "std.dav.MultiStatus",
		"std.http.bhttp.Request", "std.http.priority.Update", "std.http.metadata.Dates", "std.http.altsvc.Frame",
		"std.web.securitytxt.Check", "std.http.signature.Base", "std.http.linktemplate.Expand", "std.http.prefer.Dav",
		"std.mail.Parse", "std.mail.mime.Decode", "std.mail.mediatype.Lookup", "std.mail.smtp.Receive",
		"std.mail.submission.Plan", "std.mail.imap.Read", "std.mail.pop3.Read", "std.net.syslog.Parse", "std.net.irc.Receive",
		"std.bytes.Base64Url", "std.bytes.Unbase64Url", "std.formats.csv.Decode", "std.formats.csv.Encode", "std.formats.csv.Records",
		"std.formats.csv.StartRecords", "std.formats.csv.Feed", "std.formats.csv.Finish",
		"std.formats.json.ParseWithin", "std.formats.json.ProjectWithin", "std.formats.json.At", "std.formats.json.As", "std.formats.json.Raw",
		"std.formats.json.Pointer", "std.formats.json.Fragment", "std.formats.json.Patch", "std.formats.json.MergePatch", "std.formats.json.Path",
		"std.formats.json.Canonicalize", "std.formats.json.ParseSequence", "std.formats.json.WriteSequence", "std.formats.csv.Fragment",
		"std.cbor.Parse", "std.cbor.Write", "std.cbor.cddl.Validate", "std.formats.yaml.ParseStream", "std.formats.yaml.Fragment",
		"std.formats.xml.Parse", "std.formats.xml.ParseWithin", "std.formats.xml.Attribute", "std.formats.xml.Descendants",
		"std.formats.xml.Encode", "std.formats.xml.DecodeWithin", "std.formats.xml.Write", "std.formats.xml.Element", "std.formats.xml.As",
		"std.data.table.InnerJoin", "std.math.stats.FitLine", "std.array.SegmentedSum", "std.collections.map.Diff",
		"std.calendar.AddMonths", "std.calendar.InZone", "std.calendar.Resolve",
		"std.time.UnixMilliseconds", "std.task.stream.Zip",
		"std.io.ReadAll", "std.io.ReadExactly", "std.io.ReadText", "std.io.SkipExactly", "std.io.ReadUntil",
	} {
		if got := bindings[name]; got != "Hapanta" {
			t.Errorf("%s should need no native provider, got %q", name, got)
		}
	}
	for helper, scope := range map[string]string{
		"std.io.fs.ReadBytes": "std.io.fs.WithRead", "std.io.fs.ReadText": "std.io.fs.WithRead",
		"std.io.fs.ReplaceBytes": "std.io.fs.WithReplace", "std.io.fs.ReplaceText": "std.io.fs.WithReplace",
		"std.web.api.FoldPages": "std.web.api.Call",
	} {
		if got := bindings[helper]; got == "" || got != bindings[scope] {
			t.Errorf("%s has %q, want the same bindings as %s (%q)", helper, got, scope, bindings[scope])
		}
	}

	for name, providers := range map[string]string{
		"std.task.stream.Map": "", "std.collections.map.Lookup": "", "std.storage.kv.Get": "", "std.storage.kv.CompareExchange": "native.journal.Exchange",
		"std.math.number.Convert": "", "std.text.Show": "", "std.text.Normalize": "", "std.text.FoldCase": "", "std.text.Graphemes": "", "std.text.FromUtf8": "", "std.bytes.Base64": "",
		"std.math.number.Fma":            "",
		"std.math.Sin":                   "",
		"std.math.Cos":                   "",
		"std.math.Tan":                   "",
		"std.math.Atan2":                 "",
		"std.math.SinCos":                "",
		"std.math.Hypot":                 "",
		"std.math.Expm1":                 "",
		"std.math.Log1p":                 "",
		"std.web.form.Range":             "",
		"std.web.form.Required":          "",
		"std.web.form.Rule":              "",
		"std.io.WithReader":              "native.scope.Bracket",
		"std.auth.For":                   "",
		"std.app.config.Merge":           "",
		"std.app.config.Validate":        "",
		"std.web.api.ReadWithRetry":      "native.clock.Wait",
		"std.web.api.FoldPagesWithRetry": "native.clock.Wait",
		"std.app.cli.Parse":              "",
		"std.http.TestUser":              "",
		"std.http.Can":                   "",
		"std.http.auth.Digest":           "native.crypto.Digest",
		"std.http.digest.Make":           "native.crypto.Digest",
		"std.http.ohttp.Gateway":         "native.dtls.Generate",
		"std.web.websocket.Accept":       "native.crypto.Digest",
		"std.web.websocket.Compress":     "native.deflate.Sync",
		"std.web.websocket.Expand":       "native.deflate.Unpack",
		"std.net.WithConnection":         "native.transport.Borrow",
		"std.net.WithListener":           "native.transport.Borrow",
		"std.net.udp.Exchange":           "native.transport.Datagram",
		"std.net.udp.WithPeer":           "native.transport.Peer",
		"std.net.udp.WithListener":       "native.transport.Peer",
		"std.net.udp.Join":               "",
		"std.net.udp.Leave":              "",
		"std.net.udp.Receive":            "",
		"std.net.udp.Reply":              "",
		"std.net.unix.WithConnection":    "native.transport.Borrow",
		"std.net.unix.WithListener":      "native.transport.Borrow",
		"std.net.icmp.Ping":              "native.transport.Echo",
		"std.net.mdns.Lookup":            "native.transport.Datagram",
		"std.net.quic.Exchange":          "native.transport.Quic",
		"std.net.ip.Decode":              "",
		"std.net.tcp.Encode":             "",
		"std.net.udp.Decode":             "",
		"std.net.icmp.Echo":              "",
		"std.net.dns.Decode":             "",
		"std.net.mdns.Query":             "",
		"std.net.quic.Inspect":           "",
		"std.net.proxy.Request":          "",
		"std.net.tls.WithClient":         "native.transport.Borrow",
		"std.net.tls.WithServer":         "native.transport.Borrow",
		"std.http.Serve":                 "native.listener.Compact",
		"std.web.server.Run":             "native.crypto.Digest  native.listener.Gateway",
		"std.dev.test.WithGateway":       "native.fixture.Web",
		"std.dev.test.WithBrowser":       "native.fixture.Web",
		"std.ui.Run":                     "native.window.Open",
		"std.ui.desktop.Run":             "native.window.Open",
		"std.dev.test.WithWindow":        "native.fixture.Window",
		"std.dev.test.WithServer":        "native.test.WithServer",
		"std.task.channel.WithChannel":   "native.scope.Bracket",
		"std.task.All":                   "native.scope.Parallel",
		"std.task.Race":                  "native.scope.Parallel",
		"std.task.FirstSuccess":          "native.scope.Parallel",
		"std.task.Once":                  "native.scope.Bracket",
		"std.task.Retry":                 "native.clock.Wait",
		"std.task.channel.Select":        "native.scope.Parallel",
		"std.task.stream.ParallelMap":    "native.scope.Parallel",
		"std.task.EachBounded":           "native.scope.Parallel",
		"std.task.Within":                "native.scope.Deadline",
		"std.time.Sleep":                 "native.clock.Wait",
		"std.crypto.entropy.Bytes":       "native.entropy.Read",
		"std.dev.test.WithTime":          "native.fixture.Time",
		"std.dev.test.WithSource":        "native.scope.Bound  native.scope.Bracket",
		"std.dev.analysis.Inspect":       "native.analysis.Batch",
		"std.dev.debug.Prepare":          "native.supervision.Build",
		"std.dev.debug.Control":          "native.supervision.Send",
		"std.io.fs.List":                 "native.input.Entries",
		"std.io.fs.Metadata":             "native.input.Metadata",
		"std.app.jobs.Inspect":           "native.queue.Attempts",
		"std.app.jobs.Run":               "native.queue.Work",
		"std.data.pipeline.Run":          "native.pipeline.Schedule",
		"std.storage.db.Table":           "",
		"std.storage.db.Schema":          "",
		"std.storage.db.Order":           "",
		"std.storage.db.Find":            "native.storage.Lookup",
		"std.storage.db.Insert":          "native.storage.Create",
		"std.storage.db.Select":          "native.storage.Scan",
		"std.storage.db.Replace":         "native.storage.Change",
		"std.storage.db.Remove":          "native.storage.Change",
		"std.storage.db.Plan":            "native.storage.Plan",
		"std.storage.db.Restore":         "native.storage.Restore",
		"std.storage.db.Once":            "native.storage.Once",
		"std.storage.db.Outcome":         "native.storage.Receipt",
		"std.storage.sql.Execute":        "native.statement.Run",
		"std.storage.sql.WithRows":       "native.statement.Run",
		"std.storage.sql.Transaction":    "native.statement.Transact",
		"std.dev.test.WithDatabase":      "native.fixture.Storage",
		"std.dev.test.WithQueue":         "native.fixture.Storage",
	} {
		got := strings.Split(run(t, "standard", "--bindings", name), "\n")
		expected := strings.TrimSpace(name + "  Hapanta  " + providers)
		if len(got) != 3 || got[0] != expected {
			t.Fatalf("%s produced %v, want %s", name, got, expected)
		}
	}
	time := run(t, "standard", "std.time", "--bindings")
	requireText(t, time, "native.windows.QueryPerformanceCounter", "native.windows.QueryPerformanceFrequency")
	excludeText(t, time, "native.windows.ReadFile", "std.net.")
	app := source(t, `⎕ std.io.console.Print std.text.Trim " hello "
`)
	selected := run(t, "standard", "--bindings", "--used", app)
	requireText(t, selected, "std.io.console.Print  native  native.console.Print", "std.text.Trim  Hapanta")
	excludeText(t, selected, "std.time.", "native.windows.", "std.text.Normalize")
	if selected != run(t, "standard", "--used", app, "--bindings") {
		t.Fatal("order of options changed selection")
	}
	blank := source(t, "x ← 1\n")
	requireText(t, run(t, "standard", "--bindings", "--used", blank), "members=0", "direct-native=0")
	reject(t, "standard", "--bindings", "std.math.Unknown")
	reject(t, "standard", "--bindings", "--bindings")
	reject(t, "standard", "--bindings", "--used")
	reject(t, "standard", "--bindings", "std.text", "--used", app)
	reject(t, "standard", "--bindings", "--used", app, "std.text")
}
