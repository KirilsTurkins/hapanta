#include "syntax/tree.hpp"
#include "hir/operations.hpp"
#include <optional>

#include <algorithm>
#include <initializer_list>
#include <utility>

namespace hap {
namespace {
using Tokens = std::span<const Token>;
using List = std::initializer_list<std::string_view>;
bool one(const Token& t, List any) {
    return std::any_of(any.begin(), any.end(), [&](auto x) { return t.is(x); });
}

bool opens(const Token& t) {
    return one(t, {"(", "[", "{", "⟨", "⟦"});
}
bool closes(const Token& t) {
    return one(t, {")", "]", "}", "⟩", "⟧"});
}

template <class P> size_t top(Tokens ts, P test) {
    unsigned level = 0;
    for (size_t i = 0; i < ts.size(); ++i) {
        if (!level && test(ts[i]))
            return i;
        if (opens(ts[i]))
            ++level;
        if (closes(ts[i]))
            --level;
    }
    return ts.size();
}
size_t find(Tokens ts, List any) {
    return top(ts, [&](const Token& t) { return one(t, any); });
}
std::vector<Tokens> split(Tokens ts, std::string_view separator) {
    std::vector<Tokens> parts;
    while (!ts.empty()) {
        const auto i = find(ts, {separator});
        if (!i)
            fail(ts.front().at, "missing item before " + std::string(separator));
        parts.push_back(ts.first(i));
        if (i == ts.size())
            break;
        if (i + 1 == ts.size())
            fail(ts.back().at, "missing item after " + std::string(separator));
        ts = ts.subspan(i + 1);
    }
    return parts;
}

std::shared_ptr<Expr> node(Syntax kind, const Span& at, std::string text = {}, bool verb = false,
                           std::vector<E> args = {}) {
    return std::make_shared<Expr>(Expr{kind, at, std::move(text), verb, std::move(args), {}});
}
std::string label(Tokens ts, const Span& at) {
    if (ts.size() != 1 || ts[0].kind != TokenKind::name || ts[0].verb())
        fail(at, "expected a field or axis name");
    return ts[0].text;
}

class Phrase {
    Tokens tokens;
    Span start;
    unsigned depth;
    bool has(std::string_view x) const {
        return !tokens.empty() && tokens[0].is(x);
    }
    // @ immediately followed by [labels] or a modifier's axis is a
    // suffix. A separated @ is the ordinary axis verb.
    bool axis_suffix() const {
        return has("@") && tokens.size() > 1 && tokens[0].at.line == tokens[1].at.line &&
               tokens[0].at.column + 1 == tokens[1].at.column;
    }
    Token take() {
        if (tokens.empty())
            fail(start, "incomplete expression");
        const auto t = tokens[0];
        tokens = tokens.subspan(1);
        return t;
    }
    E nested(Tokens range, const Span& at) const {
        if (range.empty())
            fail(at, "expected an expression");
        return Phrase(range, depth + 1).parse();
    }
    Tokens group() {
        const auto t = take();
        if (!opens(t))
            fail(t.at, "expected an opening delimiter");
        unsigned nesting = 1;
        size_t end = 0;
        for (; end < tokens.size(); ++end) {
            if (opens(tokens[end]))
                ++nesting;
            if (closes(tokens[end]) && !--nesting)
                break;
        }
        if (end == tokens.size())
            fail(t.at, "unclosed delimiter");
        auto inside = tokens.first(end);
        tokens = tokens.subspan(end + 1);
        return inside;
    }
    // Brackets after data are resolved as selectors or dimensions when the
    // left operand is known. A bare name can be either an index or an axis.
    E bracket(E base) {
        const auto pos = tokens[0].at;
        auto list = group();
        if (list.empty())
            fail(pos, "empty selection");
        auto result = node(Syntax::bracket, pos, {}, false, {base});
        for (auto item : list.front().is(",") ? std::vector<Tokens>{list} : split(list, ",")) {
            const auto colon = find(item, {":"});
            if (colon < item.size()) {
                auto name = label(item.first(colon), pos);
                if (std::find(result->labels.begin(), result->labels.end(), name) != result->labels.end())
                    fail(item[0].at, "duplicate axis " + name);
                result->labels.push_back(std::move(name));
                item = item.subspan(colon + 1);
            } else {
                result->labels.emplace_back();
            }
            const auto dots = find(item, {"…"});
            if (dots == item.size())
                result->args.push_back(nested(item, pos));
            else
                result->args.push_back(
                    node(Syntax::range, item[dots].at, "…", false,
                         {nested(item.first(dots), pos), nested(item.subspan(dots + 1), pos)}));
        }
        return result;
    }
    E stack(const Token& opener) {
        const bool fork = opener.is("⟦");
        auto result = node(fork ? Syntax::fork : Syntax::stack, opener.at, opener.text, fork);
        for (auto part : split(group(), "⋄"))
            result->args.push_back(nested(part, opener.at));
        if (fork && (result->args.size() != 3 || !std::all_of(result->args.begin(), result->args.end(),
                                                              [](const auto& x) { return x->verb; })))
            fail(opener.at, "a fork needs three verbs");
        return result;
    }
    E record(const Span& pos) {
        auto result = node(Syntax::record, pos);
        const auto fields = group();
        for (auto item : split(fields, ",")) {
            // A top-level comma belongs to this record. If the next
            // item has no field label, point at the separator itself.
            if (item.data() != fields.data() && (item.size() < 2 || !item[1].is(":")) &&
                find(item, {":"}) == item.size()) {
                const auto separator = static_cast<size_t>(item.data() - fields.data()) - 1;
                fail(fields[separator].at, "expected another field after the comma. "
                                           "Parenthesize a concatenation inside a field");
            }
            if (item[0].is("(")) {
                const auto colon = find(item, {":"});
                const auto& at = item[0].at;
                if (colon < 3 || colon + 1 >= item.size() || !item[colon - 1].is(")"))
                    fail(at, "expected (field expression): value");
                auto key = nested(item.first(colon), at);
                auto data = nested(item.subspan(colon + 1), item[colon].at);
                result->kind = Syntax::computed_record;
                result->labels.emplace_back();
                result->args.push_back(node(Syntax::named_item, at, {}, false, {key, data}));
                continue;
            }
            if (item.size() < 3 || !item[1].is(":"))
                fail(item[0].at, "expected a field and its value");
            auto name = label(item.first(1), item[0].at);
            if (std::find(result->labels.begin(), result->labels.end(), name) != result->labels.end())
                fail(item[0].at, "duplicate field " + name);
            result->labels.push_back(std::move(name));
            result->args.push_back(nested(item.subspan(2), item[1].at));
        }
        return result;
    }
    E relabel(E base) {
        auto mark = take();
        auto result = node(Syntax::label, mark.at, "@", false, {base});
        for (auto item : split(group(), ",")) {
            auto name = label(item, mark.at);
            if (std::find(result->labels.begin(), result->labels.end(), name) != result->labels.end())
                fail(item[0].at, "duplicate axis " + name);
            result->labels.push_back(std::move(name));
        }
        return result;
    }
    E atom() {
        if (tokens.empty())
            fail(start, "expected an argument");
        const auto t = tokens[0];
        E a;
        bool select = false;
        if (has("▦")) {
            take();
            if (!has("("))
                fail(t.at, "expected ▦(expression) for a GPU region");
            const auto body = nested(group(), t.at);
            if (body->verb || body->gpu)
                fail(t.at, "a GPU region requires a data expression");
            auto marked = std::make_shared<Expr>(*body);
            marked->gpu = true;
            a = std::move(marked);
            select = true;
        } else if (has("(")) {
            a = nested(group(), t.at);
            select = true;
        } else if (has("{")) {
            a = node(Syntax::lambda, t.at, "{}", true, {nested(group(), t.at)});
        } else if (has("[") || has("⟦")) {
            a = stack(t);
        } else if (has("⟨")) {
            a = record(t.at);
        } else {
            take();
            switch (t.kind) {
            case TokenKind::comment:
                fail(t.at, "unexpected comment inside expression");
            case TokenKind::number:
                a = node(Syntax::number, t.at, t.text);
                break;
            case TokenKind::text:
                a = node(Syntax::text, t.at, t.text);
                break;
            case TokenKind::character:
                a = node(Syntax::character, t.at, t.text);
                break;
            case TokenKind::bytes:
                a = node(Syntax::bytes, t.at, t.text);
                break;
            case TokenKind::name:
                a = node(Syntax::name, t.at, t.text, t.verb());
                select = true;
                break;
            case TokenKind::glyph:
                if (one(t, {"⍺", "⍵", "_", "·"})) {
                    a = node(t.is("·") ? Syntax::wildcard : Syntax::name, t.at, t.text);
                    select = true;
                } else if (hir::opcode(hir::primitives, t.text)) {
                    a = node(Syntax::primitive, t.at, t.text, true);
                } else
                    fail(t.at, "unexpected '" + t.text + "'");
            }
        }
        while (!a->verb && !tokens.empty()) {
            if (select && has(".")) {
                const auto mark = take();
                if (has("(")) {
                    auto name = nested(group(), mark.at);
                    a = node(Syntax::dynamic_field, mark.at, {}, false, {a, name});
                    continue;
                }
                const auto f = take();
                if (f.kind != TokenKind::name)
                    fail(f.at, "expected name after '.'");
                a = node(Syntax::field, f.at, f.text, f.verb(), {a});
            } else if (select && has("[")) {
                a = bracket(a);
            } else if (axis_suffix() && tokens[1].is("[")) {
                a = relabel(a);
            } else
                break;
        }
        if (t.is("_") && a->kind != Syntax::name)
            a = node(Syntax::focus, t.at, "_", true, {a});
        return a;
    }
    E data(E base) {
        if (!has("‿"))
            return base;
        auto s = node(Syntax::strand, tokens[0].at, "‿", false, {base});
        while (has("‿")) {
            take();
            auto x = atom();
            if (x->verb)
                fail(x->at, "expected data in a strand");
            s->args.push_back(std::move(x));
        }
        return s;
    }
    E postfix(E v) {
        if (!v->verb)
            fail(v->at, "expected a verb");
        while (!tokens.empty()) {
            if (one(tokens[0], {"/", "\\", "¨", "⌸", "⍨", "∵", "⌜"})) {
                auto t = take();
                if (t.is("/") && has("₂"))
                    t.text += take().text;
                auto m = node(Syntax::modifier, t.at, t.text, true, {v});
                if (one(t, {"/", "\\", "/₂"}) && axis_suffix()) {
                    take();
                    auto axis = take();
                    if (axis.kind != TokenKind::name && axis.kind != TokenKind::number)
                        fail(axis.at, "expected an axis name or index");
                    m->labels.push_back(axis.text);
                }
                v = std::move(m);
            } else if (one(tokens[0], {"⍤", "⍣", "⌺"})) {
                const auto t = take();
                auto m = node(Syntax::modifier, t.at, t.text, true, {v});
                if (has("(")) {
                    auto list = group();
                    const auto parts = t.is("⍤") ? split(list, ",") : std::vector<Tokens>{list};
                    if (parts.empty() || parts.size() > 2)
                        fail(t.at, "invalid rank");
                    for (auto item : parts)
                        m->args.push_back(nested(item, t.at));
                } else {
                    auto n = take();
                    if (n.kind != TokenKind::number)
                        fail(n.at, "expected a literal or parenthesized count");
                    m->args.push_back(node(Syntax::number, n.at, n.text));
                }
                v = std::move(m);
            } else
                break;
        }
        return v;
    }
    E word() {
        auto a = atom();
        if (!a->verb) {
            a = data(a);
            if (!has("⊸"))
                return a;
            const auto t = take();
            return node(Syntax::modifier, t.at, t.text, true, {a, postfix(atom())});
        }
        a = postfix(a);
        if (!tokens.empty() && one(tokens[0], {"∘", "⍥", "⌾", ".", "⟜"})) {
            const auto t = take();
            auto right = atom();
            if (t.is("⟜")) {
                if (right->verb)
                    fail(right->at, "right binding expects data");
                right = data(right);
            } else
                right = postfix(right);
            a = node(Syntax::modifier, t.at, t.text, true, {a, right});
        }
        return a;
    }

  public:
    Phrase(Tokens ts, unsigned level) : tokens(ts), start(ts.front().at), depth(level) {
        if (depth > 192)
            fail(start, "expression nesting exceeds 192");
    }
    E parse() {
        E a = word();
        if (tokens.empty())
            return a;
        E left;
        // A direct field view can name a path for optional lookup.
        // Keep ordinary prefix application for a view in every other phrase.
        if (!a->verb || (a->kind == Syntax::focus && has("⍙"))) {
            left = a;
            a = word();
            if (!a->verb)
                fail(a->at, "adjacent data require a verb or ‿");
        }
        if (tokens.empty())
            fail(a->at, "missing right argument");
        auto right = nested(tokens, a->at);
        const bool transition = left && a->kind == Syntax::primitive && a->text == "⍠";
        if (right->verb && right->kind != Syntax::lambda && right->kind != Syntax::focus && !transition)
            fail(right->at, "incomplete phrase, use ∘ to compose verbs");
        return node(Syntax::call, a->at, {}, false, {a, left, right});
    }
};

E pattern(Tokens ts, const Span& at) {
    if (ts.empty())
        fail(at, "missing pattern");
    if (ts.front().is("∷")) {
        if (ts.size() != 2 || ts.back().kind != TokenKind::name || ts.back().verb())
            fail(at, "a form parameter needs one name");
        return node(Syntax::form_parameter, ts.back().at, ts.back().text);
    }
    if (ts.front().is("…")) {
        if (ts.size() != 2 || !(ts.back().kind == TokenKind::name || ts.back().is("_")))
            fail(at, "residual pattern requires a name or _");
        return node(Syntax::residual, ts.back().at, ts.back().text);
    }
    return expression(ts);
}

class FileParser {
    std::vector<Line> lines;
    size_t index = 0;
    AnalysisScan* capture = nullptr;

    std::optional<Stmt> statement(const Line& line, unsigned depth) {
        const auto indent = line.indent;
        const Tokens ts = line.tokens;
        const auto sep = find(ts, {"←", "⇐", "⊨", "↞", ":"});
        Stmt s;
        s.at = ts[0].at;
        s.value_at = s.at.position();
        s.end = ts.back().end();
        if (sep == ts.size()) {
            s.kind = Statement::result;
            s.value = expression(ts);
        } else {
            const auto& t = ts[sep];
            if (!sep)
                fail(t.at, "missing statement head");
            auto lhs = ts.first(sep);
            const auto rhs = ts.subspan(sep + 1);
            if (t.is("⊨")) {
                if (sep == 1 && ts[0].kind == TokenKind::text) {
                    s.kind = Statement::test;
                    s.name = ts[0].text;
                } else {
                    s.kind = Statement::law;
                    s.effect = lhs[0].is("⎕");
                    if (s.effect)
                        lhs = lhs.subspan(1);
                    if (lhs.empty())
                        fail(t.at, "expected a request call before ⊨");
                    s.left = expression(lhs);
                }
            } else if (t.is(":") || t.is("↞")) {
                s.kind = t.is(":") ? Statement::guard : Statement::bind_tag;
                s.left = expression(lhs);
            } else {
                s.shared = t.is("⇐");
                if (s.shared && depth)
                    fail(t.at, "only top-level bindings may be shared");
                s.effect = lhs[0].is("⎕");
                s.gpu = lhs[0].is("▦");
                if (s.effect || s.gpu)
                    lhs = lhs.subspan(1);
                if (lhs.empty())
                    fail(t.at, "expected an equation heading");
                if (lhs[0].is("▦") || (s.gpu && lhs[0].is("⎕")))
                    fail(s.at, "GPU equations must be pure and have only one placement mark");
                if (s.gpu && lhs.size() == 1)
                    fail(s.at, "▦ requires an equation heading or ▦(expression)");
                if (!s.effect && lhs.size() == 1 && (lhs[0].kind == TokenKind::name || lhs[0].is("_"))) {
                    if (s.shared && lhs[0].is("_"))
                        fail(s.at, "a discard cannot be shared");
                    s.kind = Statement::definition;
                    s.name = lhs[0].text;
                    s.name_at = lhs[0].at;
                } else {
                    const auto verb = top(lhs, [](const Token& x) { return x.verb(); });
                    if (verb == lhs.size())
                        fail(s.at, "expected a name or an equation heading");
                    s.kind = Statement::equation;
                    s.name = lhs[verb].text;
                    s.name_at = lhs[verb].at;
                    if (verb)
                        s.left = pattern(lhs.first(verb), s.at);
                    s.right = pattern(lhs.subspan(verb + 1), s.at);
                }
            }
            if (!rhs.empty()) {
                s.value_at = rhs.front().at.position();
                s.value = expression(rhs);
            } else {
                if (s.kind != Statement::equation && s.kind != Statement::test)
                    fail(t.at, "expected an expression after " + t.text);
                if (index >= lines.size() || lines[index].indent <= indent)
                    fail(t.at, "expected an indented body");
                s.body = block(lines[index].indent, depth + 1);
                if (s.body.empty())
                    return {}; // All the children were malformed.
                s.end = s.body.back().end;
            }
        }

        return s;
    }

    Block block(unsigned indent, unsigned depth) {
        Block out;
        while (index < lines.size()) {
            const auto& line = lines[index];
            if (line.indent < indent)
                break;
            ++index;
            try {
                if (line.indent != indent)
                    fail(line.tokens[0].at, "unexpected indentation");
                if (depth > 64)
                    fail(line.tokens[0].at, "too many nested blocks");
                if (auto parsed = statement(line, depth))
                    out.push_back(std::move(*parsed));
            } catch (const Diagnostic& error) {
                if (!capture)
                    throw;
                capture->report(error);
                // The failed heading owns its indented body. Do not turn
                // those local declarations into siblings of the heading.
                while (index < lines.size() && lines[index].indent > indent)
                    ++index;
            }
        }
        return out;
    }

  public:
    explicit FileParser(const Source& source) : lines(lex(source)) {}
    FileParser(const Source& source, AnalysisScan& scan)
        : lines(scan_document(source, scan)), capture(&scan) {}
    Block file() {
        return block(0, 0);
    }
};
} // namespace

E expression(Tokens tokens) {
    if (tokens.empty())
        throw std::logic_error("parser received an empty token range");
    return Phrase(tokens, 0).parse();
}
Block parse(const Source& source) {
    return FileParser(source).file();
}
Block parse_for_analysis(const Source& source, AnalysisScan& scan) {
    return FileParser(source, scan).file();
}

} // namespace hap
