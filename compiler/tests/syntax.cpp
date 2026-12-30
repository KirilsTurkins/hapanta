#include "syntax/tree.hpp"
#include "common/decimal.hpp"
#include <limits>

#include <iostream>

using namespace hap;
namespace fs = std::filesystem;
static void check(bool b, const char* message) {
    if (!b)
        throw std::runtime_error(message);
}
static void decimal_inputs() {
    float x{};
    double y{};
    check(parse_decimal("-0.00e+3", x) && x == 0 && std::signbit(x), "missing sign on zero");
    check(parse_decimal("1.40129846e-45", x) && x == std::numeric_limits<float>::denorm_min(),
          "incorrect f32 subnormal");
    check(parse_decimal("4.9406564584124654e-324", y) && y == std::numeric_limits<double>::denorm_min(),
          "incorrect f64 subnormal");
    check(parse_decimal("1.0000000596046447753906250001", x) && x == std::nextafter(1.f, 2.f),
          "double rounding of f32 input");
    check(parse_decimal("-1.25e+2", y) && y == -125, "invalid signed exponent");
    for (auto bad :
         {"", ".", "-", "+3", " 2", "1.0 ", "0x1p0", "nan", "-inf", "1,23", "3e", "1e500", "-1e-500"})
        check(!parse_decimal(bad, y) && y == -125, "invalid decimal or changed value after failure");
    check(!parse_decimal("3.5e38", x) && !parse_decimal("1e-47", x), "accepted out of range f32");
}
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) try {
#else
int main(int argc, char** argv) try {
#endif
    decimal_inputs();
    if (argc != 2)
        throw std::runtime_error("expected a project directory");
    const fs::path root(argv[1]);
    size_t files = 0, statements = 0, tests = 0, failed = 0;
    for (auto dir : {"tools/benchmarker/suites", "tools/accounts", "tools/lsp", "tools/dap",
                     "tools/publisher", "tools/releaser", "tools/linter", "tools/formatter", "tools/starters",
                     "library/packages", "compiler/tests", "library/tests"}) {
        for (const auto& file : fs::recursive_directory_iterator(root / dir)) {
            if (file.path().extension() != ".hap")
                continue;
            try {
                const auto source = Source::read(file.path());
                auto p = parse(source);
                AnalysisScan scan;
                const auto inspected = parse_for_analysis(source, scan);
                if (!scan.errors.empty())
                    throw scan.errors.front();
                check(p.size() == inspected.size(), "inspection changed a valid block");
                for (size_t i = 0; i < p.size(); ++i)
                    check(p[i].name == inspected[i].name && p[i].kind == inspected[i].kind &&
                              p[i].end.line == inspected[i].end.line &&
                              p[i].end.utf16_column == inspected[i].end.utf16_column,
                          "inspection changed a statement range");
                for (auto& s : p)
                    tests += s.kind == Statement::test;
                ++files;
                statements += p.size();
            } catch (const std::exception& e) {
                std::cerr << e.what() << '\n';
                ++failed;
            }
        }
    }
    std::cout << files << " sources, " << statements << " statements, " << tests << " tests\n";
    check(!failed && files >= 20 && tests >= 100, "missing source coverage");
    auto parsed = parse({"group", "Double (3i32) + 1i32\n(Double 3i32) + 1i32\n×⍨ x + y\n"});
    check(parsed.size() == 3 && parsed[0].value->args[0]->text == "Double" &&
              parsed[0].value->args[2]->args[0]->text == "+" && parsed[1].value->args[0]->text == "+" &&
              parsed[2].value->args[0]->text == "⍨",
          "grouping and modifier attachment");
    auto spans =
        parse({"spans", "Label x ← ⟨msg: \"🚀\",\r\n           value: x⟩ ⍝ Note\nPrint y ← \"🚀\"\n"});
    check(spans.size() == 2 && spans[0].value_at.column == 11 && spans[0].end.line == 2 &&
              spans[0].end.column == 21 && spans[1].end.column == 14 && spans[1].end.utf16_column == 15,
          "source ranges include closing delimiters and exclude trailing comments");
    for (const auto* bad : {"\xc0\x80", "a * b", "⍴ (a]", "x ←", "x y", "a ⊨", "⟨x: 1,x: 2⟩", "⟦+ ⋄ ×⟧",
                            "x ← \"", "a[1…]", "⟨x: 0,⟩", "A B", "x ¯", "3 +"}) {
        try {
            (void)parse({"negative", bad});
            throw std::runtime_error(std::string("unexpected parse: ") + bad);
        } catch (const Diagnostic& error) {
            AnalysisScan scan;
            (void)parse_for_analysis({"negative", bad}, scan);
            check(!scan.errors.empty() && scan.errors.front().where.column == error.where.column &&
                      scan.errors.front().message == error.message,
                  "inspection lost a primary syntax error");
        }
    }
    try {
        (void)parse({"column", "幅 ← 1 * 2"});
        throw std::runtime_error("expected error");
    } catch (const Diagnostic& e) {
        check(e.where.column == 7, "Unicode column");
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
