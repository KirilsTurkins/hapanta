package app

import (
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"testing"
	"time"
)

func (i installation) libraryGuide(name string) string {
	return filepath.Join(i.root, "docs", "library", "guides", filepath.FromSlash(name))
}

func guideListings(t *testing.T, path string) []string {
	t.Helper()
	markdown := strings.ReplaceAll(string(read(t, path)), "\r\n", "\n")
	var blocks []string
	for _, m := range regexp.MustCompile("(?ms)^```hapanta\n(.*?)\n```$").FindAllStringSubmatch(markdown, -1) {
		blocks = append(blocks, m[1])
	}
	if len(blocks) == 0 {
		t.Fatalf("no Hapanta examples in %s", path)
	}
	return blocks
}

func guideProgram(t *testing.T, path, prefix string) string {
	t.Helper()
	for _, block := range guideListings(t, path) {
		if strings.HasPrefix(block, prefix) {
			return block
		}
	}
	t.Fatalf("no Hapanta block beginning %q in %s", prefix, path)
	return ""
}

// Removing checkout-only instructions can leave a heading with no content.
// A subsection counts as content. Ignore shell comments inside examples.
func checkGuideSections(t *testing.T, page, content string) {
	t.Helper()
	var heading string
	var level int
	inExample := false
	for _, line := range strings.Split(content, "\n") {
		line = strings.TrimSpace(line)
		if line == "" {
			continue
		}
		if strings.HasPrefix(line, "```") {
			inExample = !inExample
		}
		prefix, _, _ := strings.Cut(line, " ")
		if inExample || len(prefix) > 6 || strings.Trim(prefix, "#") != "" {
			heading = ""
			continue
		}
		if heading != "" && len(prefix) <= level {
			t.Errorf("%s: empty installed section %q", page, heading)
		}
		heading, level = line, len(prefix)
	}
	if heading != "" {
		t.Errorf("%s: empty installed section %q", page, heading)
	}
}

func TestStandardGuides(t *testing.T) {
	env := installed(t)
	guide := filepath.Join(env.root, "docs", "guides")
	t.Run("distribution", func(t *testing.T) {
		root := filepath.Join(filepath.Dir(tool(t)), "standard")
		links := regexp.MustCompile(`\]\(([^)# ]+)(?:#[^)]*)?\)`)
		source := filepath.Join(env.root, "docs", "library")
		err := filepath.WalkDir(source, func(path string, entry os.DirEntry, err error) error {
			if err != nil {
				return err
			}
			page, err := filepath.Rel(source, path)
			if err != nil {
				return err
			}
			if page == "catalog" || page == "maintainers" {
				if _, err := os.Stat(filepath.Join(root, page, "README.md")); !os.IsNotExist(err) {
					t.Errorf("%s must stay in the checkout", page)
				}
				return filepath.SkipDir
			}
			if entry.IsDir() || filepath.Ext(path) != ".md" {
				return nil
			}
			installed := filepath.Join(root, page)
			content := string(read(t, installed))
			excludeText(t, content, "<!-- checkout -->")
			checkGuideSections(t, page, content)
			for _, link := range links.FindAllStringSubmatch(content, -1) {
				if strings.Contains(link[1], "://") {
					continue
				}
				name := filepath.FromSlash(link[1])
				target := filepath.Join(filepath.Dir(installed), name)
				relative, err := filepath.Rel(filepath.Dir(root), target)
				if err != nil || filepath.IsAbs(name) || !filepath.IsLocal(relative) {
					t.Errorf("%s: link outside installation: %s", page, name)
				} else if _, err := os.Stat(target); err != nil {
					t.Errorf("%s: %v", page, err)
				}
			}
			return nil
		})
		if err != nil {
			t.Fatal(err)
		}
	})
	t.Run("brokers", func(t *testing.T) {
		listings := guideListings(t, env.libraryGuide("messaging/brokers.md"))
		for _, mode := range bothModes {
			env.test(t, env.write(t, strings.Join(listings, "\n\n")), 16, mode...)
		}
	})
	t.Run("messaging", func(t *testing.T) {
		for _, listing := range guideListings(t, env.libraryGuide("messaging/mail.md")) {
			for _, mode := range bothModes {
				env.test(t, env.write(t, listing), 1, mode...)
			}
		}
	})
	t.Run("indexes", func(t *testing.T) {
		listings := guideListings(t, env.libraryGuide("core/indexes.md"))
		for _, mode := range bothModes {
			env.test(t, env.write(t, strings.Join(listings, "\n\n")), 9, mode...)
		}
	})
	t.Run("graphs", func(t *testing.T) {
		listings := guideListings(t, env.libraryGuide("math/graphs.md"))
		for _, mode := range bothModes {
			env.test(t, env.write(t, strings.Join(listings, "\n\n")), 6, mode...)
		}
	})
	t.Run("backend", func(t *testing.T) {
		listings := guideListings(t, env.libraryGuide("web/backend.md"))
		for _, mode := range bothModes {
			env.test(t, env.write(t, strings.Join(listings, "\n\n")), 4, mode...)
		}
	})
	t.Run("digest", func(t *testing.T) {
		listing := guideProgram(t, env.libraryGuide("application/host.md"), `"Finish a digest`)
		for _, mode := range bothModes {
			env.test(t, env.write(t, listing), 1, mode...)
		}
	})
	t.Run("webdav", func(t *testing.T) {
		listings := guideListings(t, env.libraryGuide("web/webdav.md"))
		for _, mode := range bothModes {
			env.test(t, env.write(t, strings.Join(listings, "\n\n")), 4, mode...)
		}
	})
	t.Run("text-processing", func(t *testing.T) {
		listings := guideListings(t, env.libraryGuide("text/processing.md"))
		for _, mode := range bothModes {
			env.test(t, env.write(t, strings.Join(listings, "\n\n")), 6, mode...)
		}
	})
	t.Run("advanced-http", func(t *testing.T) {
		for _, listing := range guideListings(t, env.libraryGuide("web/advanced-http.md")) {
			for _, mode := range bothModes {
				env.test(t, env.write(t, listing), 1, mode...)
			}
		}
	})
	t.Run("web", func(t *testing.T) {
		for _, listing := range guideListings(t, env.libraryGuide("web/http.md")) {
			for _, mode := range bothModes {
				env.test(t, env.write(t, listing), 1, mode...)
			}
		}
	})
	t.Run("codecs", func(t *testing.T) {
		for _, name := range []string{
			"formats/encodings.md",
			"formats/properties.md",
			"formats/interchange.md",
			"security/authorization.md",
			"directory/scim.md",
			"security/advanced-oauth.md",
			"network/telemetry.md",
			"network/realtime.md",
			"security/certificates.md",
			"time/calendars.md",
		} {
			for _, listing := range guideListings(t, env.libraryGuide(name)) {
				for _, mode := range bothModes {
					env.test(t, env.write(t, listing), 1, mode...)
				}
			}
		}
		for i, mode := range bothModes {
			args := append([]string{"--grant", "entropy"}, mode...)
			exe := env.build(t, "library/tests/fixtures/data/uuid.hap", []string{"uuid", "uuid-ref"}[i], args...)
			env.success(t, exe, "", "")
		}
	})
	t.Run("network", func(t *testing.T) {
		for _, listing := range guideListings(t, env.libraryGuide("network/protocols.md")) {
			for _, mode := range bothModes {
				env.test(t, env.write(t, listing), 1, mode...)
			}
		}
	})
	t.Run("debugging", func(t *testing.T) {
		testListings(t, filepath.Join(guide, "debugging.md"))
	})
	t.Run("pages", testPageClient)
	t.Run("read-policy", testReadPolicy)
	t.Run("xml", testXMLGuide)
	t.Run("reports", func(t *testing.T) {
		env := installed(t)
		page := filepath.Join(guide, "reports.md")
		src := env.write(t, guideProgram(t, page, "query ←"))
		example := string(read(t, page))
		feed := `[{"team":"red","points":4,"title":"Fix build"},{"team":"blue","points":1},{"team":"red","points":3}]`
		query := "team=blue&team=red&minimum=2"
		want := `[{"points":0,"team":"blue"},{"points":7,"team":"red"}]`
		requireText(t, example, feed, query, want)
		for _, opts := range bothModes {
			env.test(t, src, 2, opts...)
			app := env.build(t, src, "report"+strings.Join(opts, ""), opts...)
			for _, c := range []struct {
				raw, body, result, diagnostic string
			}{
				{query, feed, want, ""},
				{"team=red&team=%CE%BB&minimum=0", "[]", `[{"points":0,"team":"red"},{"points":0,"team":"λ"}]`, ""},
				{query + "&minimum=3", feed, "", "Check the query fields"},
				{"minimum=0", feed, "", "Check the query fields"},
				{"team=&minimum=0", feed, "", "Check the query fields"},
				{query, `[{"team":"red","points":3,"other":[1,]}]`, "", "Check the ticket feed"},
			} {
				exit := 0
				if c.diagnostic != "" {
					exit = 2
				}
				got, err := env.invoke(t, app, c.body+"\n", exit, c.raw)
				if strings.TrimSpace(got) != c.result || strings.TrimSpace(err) != c.diagnostic {
					t.Fatalf("report %q got %q stderr %q, want %q", c.raw, got, err, c.result)
				}
			}
		}
	})
	t.Run("dashboard", func(t *testing.T) {
		env := installed(t)
		page := filepath.Join(guide, "dashboard.md")
		src := env.write(t, guideProgram(t, page, "line ←"))
		for _, opts := range bothModes {
			env.test(t, src, 1, opts...)
			name := "stock" + strings.Join(opts, "")
			tree := directory(t, env.work, name)
			app := env.build(t, src, name, append(opts, "--grant", "files=read:"+tree, "--grant", "window=hidden")...)
			readError := "Cannot read stock.csv within 64 KiB"
			dataError := "Check the stock header and rows"
			for _, c := range []struct{ file, message string }{
				{"", readError}, // Missing file.
				{strings.Repeat("x", 65537), readError},
				{"item,units\nBolt,two\n", dataError},
				{"item,price\nBolt,2\n", dataError},
			} {
				if c.file != "" {
					save(t, filepath.Join(tree, "stock.csv"), c.file)
				}
				out, err := env.invoke(t, app, "", 2)
				if out != "" || strings.TrimSpace(err) != c.message {
					t.Fatalf("dashboard got %q stderr %q, want %q", out, err, c.message)
				}
			}
		}
	})
	t.Run("imports", func(t *testing.T) {
		env := installed(t)
		page := filepath.Join(guide, "imports.md")
		src := env.write(t, guideProgram(t, page, "delivery ←"))
		markdown := strings.ReplaceAll(string(read(t, page)), "\r\n", "\n")
		_, rest, found := strings.Cut(markdown, "```csv\n")
		sample, _, closed := strings.Cut(rest, "```")
		if !found || !closed {
			t.Fatal("missing deliveries sample")
		}
		// Split an astral scalar between the file provider's two 16 KiB
		// chunks. The first call can deliver the header but no data yet.
		const header = "item,units\n"
		large := header + "\"" + strings.Repeat("x", 16382-len(header)) + "🪐\",4294967295\nNut,1"
		for _, opts := range bothModes {
			env.test(t, src, 2, opts...)
			name := "deliveries" + strings.Join(opts, "")
			tree := directory(t, env.work, name)
			app := env.build(t, src, name, append(opts, "--grant", "files=read:"+tree)...)
			for _, c := range []struct{ file, total, diagnostic string }{
				{"", "", "Cannot read deliveries.csv"}, // Missing.
				{sample, "23", ""},
				{strings.ReplaceAll(sample, "\n", "\r\n"), "23", ""},
				{header, "0", ""},
				{large, "4294967296", ""},
				{header + "Bolt,8\nPrivate,-1", "", "Invalid units in data row 2 at byte 18"},
				{header + "Bolt,8\nPrivate,-1\n", "", "Invalid units in data row 2 at byte 18"},
				{"item,qty\nBolt,1\n", "", "Expected item and units columns"},
				{header + "x\"", "", "Malformed CSV at byte 12"},
				{header + strings.Repeat("z", 24577) + ",1\n", "", "CSV limit exceeded"},
			} {
				if c.file != "" {
					save(t, filepath.Join(tree, "deliveries.csv"), c.file)
				}
				exit := 0
				if c.diagnostic != "" {
					exit = 2
				}
				out, err := env.invoke(t, app, "", exit)
				if strings.TrimSpace(out) != c.total || strings.TrimSpace(err) != c.diagnostic {
					t.Fatalf("deliveries input of %d bytes got %q stderr %q, want %q stderr %q",
						len(c.file), out, err, c.total, c.diagnostic)
				}
			}
		}
	})
	t.Run("tour", func(t *testing.T) {
		tour := filepath.Join(guide, "tour.md")
		values := save(t, filepath.Join(env.work, "route.hap"), guideProgram(t, tour, "⍝ Each journey"))
		app := save(t, filepath.Join(env.work, "report.hap"), guideProgram(t, tour, "today ←"))
		env.test(t, values, 2)
		if got := strings.TrimSpace(env.compiler(t, "run", app)); got != "42" {
			t.Fatalf("bottle count %q", got)
		}
	})
	t.Run("introduction", func(t *testing.T) {
		host := guideProgram(t, env.libraryGuide("application/host.md"), "⎕ Main")
		instant := strings.TrimSpace(env.compiler(t, "run", env.write(t, host), "--grant", "clock"))
		if _, err := time.Parse(time.RFC3339Nano, instant); err != nil || !regexp.MustCompile(`^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(\.\d{1,9})?Z$`).MatchString(instant) {
			t.Fatalf("invalid UTC instant %q (%v)", instant, err)
		}
	})
	examples := filepath.Join(guide, "examples.md")
	const fileTotalsPrefix = "s Add ⟨number:"
	t.Run("calculations", func(t *testing.T) {
		for _, name := range []string{examples, filepath.Join(guide, "..", "conventions.md")} {
			for _, listing := range guideListings(t, name) {
				if strings.HasPrefix(listing, fileTotalsPrefix) {
					continue
				} // Launch separately with a file grant.
				title, _, _ := strings.Cut(listing, "\n")
				t.Run(title, func(t *testing.T) {
					src := env.write(t, listing)
					for _, opts := range bothModes {
						env.test(t, src, 1, opts...)
					}
				})
			}
		}
	})
	t.Run("marketplace", func(t *testing.T) {
		suite := filepath.Join(env.root, "tools", "benchmarker", "suites", "macro")
		program := filepath.Join(suite, "marketplace", "marketplace.hap")
		page := string(read(t, filepath.Join(suite, "README.md")))
		want := "⟨customer: 7, gross: 18, receipts: [1 3 0 4 2 3 1 3], refunds: 1, returned: 12, sales: 2⟩"
		requireText(t, page, "marketplace/marketplace.hap", want)
		for _, opts := range bothModes {
			out := env.compiler(t, append([]string{"run", program}, opts...)...)
			if strings.TrimSpace(out) != want {
				t.Fatalf("unexpected marketplace result %q", out)
			}
		}
	})
	t.Run("providers", func(t *testing.T) {
		blocks := guideListings(t, filepath.Join(guide, "providers.md"))
		src := env.write(t, strings.Join(blocks, "\n\n"))
		for _, opts := range bothModes {
			env.test(t, src, 2, opts...)
		}
	})
	t.Run("fileTotals", func(t *testing.T) {
		body := guideProgram(t, examples, fileTotalsPrefix)
		program := env.build(t, env.write(t, body), "report", "--grant", "files=read:"+env.work, "--grant", "stdout")
		for _, c := range []struct {
			input string
			exit  int
			want  string
		}{{"", 0, "0"}, {" 12\n-4\n7", 0, "15"}, {"1\n\n\xc0", 2, ""}} {
			save(t, filepath.Join(env.work, "input"), c.input)
			reply := command{exit: c.exit, silentExit: true, isolated: true}.execute(t, program)
			if got := strings.TrimSpace(string(reply.stdout)); got != c.want || len(reply.stderr) != 0 {
				t.Errorf("input %q got %q, want %q (stderr %q)", c.input, got, c.want, reply.stderr)
			}
		}
	})
	t.Run("builds", func(t *testing.T) {
		page := filepath.Join(guide, "builds.md")
		blocks := guideListings(t, page)
		if len(blocks) != 4 {
			t.Fatalf("expected two workspace manifests and two programs in %s", page)
		}
		project := filepath.Join(env.work, "orchard")
		env.compiler(t, "new", "cli", project)
		save(t, filepath.Join(project, "workspace.hap"), blocks[0])
		workspaceBuild(t, project, true, "build", "--target", "build-ci", "--plan")
		workspaceBuild(t, project, true, "build", "--target", "package-all")
		env.compiler(t, "inspect-release", filepath.Join(project, ".hapanta/build/main-1.0.0.hir"))
		env.compiler(t, "inspect-library", filepath.Join(project, ".hapanta/build/commands/library-1.0.0.hlib"))

		root := directory(t, env.work, "generator example")
		save(t, filepath.Join(root, "workspace.hap"), blocks[1])
		content := string(read(t, page))
		for i, member := range []string{"generator", "app"} {
			dir := directory(t, root, member)
			_, row, found := strings.Cut(content, "`"+member+"/package.hap` | `")
			if !found {
				t.Fatalf("missing %s manifest in %s", member, page)
			}
			manifest, _, _ := strings.Cut(row, "`")
			save(t, filepath.Join(dir, "package.hap"), manifest)
			save(t, filepath.Join(dir, "main.hap"), blocks[i+2])
		}
		workspaceBuild(t, root, true, "build", "--target", "assemble", "--plan")
		generated := filepath.Join(root, "app", "generated.hap")
		absent(t, generated)
		work := command{dir: root, isolated: true}
		work.execute(t, tool(t), "build", "--target", "generate", "--allow-run", "--grant", "files=replace:app", "--", "generated.hap")
		requireText(t, string(read(t, generated)), "Value n ⇐ n + n")
		workspaceBuild(t, root, true, "build", "--target", "assemble", "--allow-run")
		env.success(t, filepath.Join(root, ".hapanta/build/app", executableName("main")), "", "42")
	})
	t.Run("dependency", func(t *testing.T) {
		page := filepath.Join(guide, "packages.md")
		prices := directory(t, env.work, "prices")
		shop := directory(t, env.work, "shop")
		writeFile := func(dir, file, prefix string) string {
			return save(t, filepath.Join(dir, file), guideProgram(t, page, prefix))
		}
		producer := writeFile(prices, "package.hap", `⟨name: "orchard/prices"`)
		invoice := writeFile(prices, "invoice.hap", "Total lines")
		tests := writeFile(prices, "tests.hap", `"Line totals`)
		env.test(t, tests, 1)
		writeFile(env.work, "workspace.hap", "⟨members:")
		consumer := writeFile(shop, "package.hap", `⟨name: "local/shop"`)
		app := writeFile(shop, "main.hap", "lines ←")
		if got := strings.TrimSpace(env.compiler(t, "run", app)); got != "23" {
			t.Fatalf("invoice total %q", got)
		}
		used := strings.Fields(env.compiler(t, "standard", "--used", app))
		if len(used) == 0 || used[0] != "std.io.console.Print" {
			t.Fatalf("unexpected dependencies %q", used)
		}
		// Follow the guide's one-change-at-a-time exercise on the same files.
		guideText := string(read(t, page))
		for _, change := range []struct{ file, from, to, diagnostic string }{
			{invoice, "Total lines ⇐", "Total lines ←", "unbound name orchard/prices/invoice.Total"},
			{producer, `exposes: ["invoice"]`, "exposes: []", "invoice is private to orchard/prices"},
			{producer, "orchard/prices", "orchard/other", "dependency orchard/prices missing"},
			{consumer, "cost:", "fee:", "unknown qualified verb cost.invoice.Total"},
		} {
			original := string(read(t, change.file))
			requireText(t, original, change.from)
			requireText(t, guideText, change.diagnostic)
			save(t, change.file, strings.Replace(original, change.from, change.to, 1))
			requireText(t, reject(t, "check", app), change.diagnostic)
			if change.file == producer {
				run(t, "check", tests)
			}
			save(t, change.file, original)
		}
		run(t, "check", app)
	})
}

func TestLibraryExamples(t *testing.T) {
	env := installed(t)
	catalog := filepath.Join(env.root, "docs", "library", "catalog")
	files, err := filepath.Glob(filepath.Join(catalog, "*.md"))
	if err != nil || len(files) < 2 {
		t.Fatalf("missing library catalog: %v", err)
	}
	for _, file := range files {
		if filepath.Base(file) == "README.md" {
			continue
		}
		t.Run(filepath.Base(file), func(t *testing.T) {
			for _, listing := range guideListings(t, file) {
				src := env.write(t, listing)
				for _, opts := range bothModes {
					env.test(t, src, 1, opts...)
				}
			}
		})
	}
}

func TestStandardProcess(t *testing.T) {
	for _, mode := range bothModes {
		env := installed(t)
		options := append([]string{"--grant", "env=HAPANTA_CHILD,HAPANTA_PARENT", "--grant", "argv", "--grant", "stdout"}, mode...)
		child := env.build(t, "library/tests/fixtures/system/child.hap", "child test", options...)
		args := append([]string{"run", "library/tests/fixtures/system/process.hap", "--grant", "env=HAPANTA_PARENT", "--grant", "spawn=" + child}, mode...)
		command{dir: env.root, isolated: true, env: []string{"HAPANTA_PARENT=outer", "HAPANTA_UNLISTED=filtered"},
			stdin: []byte("hello λ\n")}.execute(t, tool(t), args...)
	}
}
