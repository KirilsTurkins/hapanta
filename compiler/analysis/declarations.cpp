#include "analysis/index.hpp"

#include <algorithm>

namespace hap::analysis {
namespace {
class DocComments {
    static constexpr std::string_view marker = "⍝";
    std::vector<std::string_view> lines;
    const Document* scanned;

    bool comment(size_t line, size_t indent) const {
        const auto text = lines[line];
        if (text.find_first_not_of(" \t") != indent || !text.substr(indent).starts_with(marker))
            return false;
        // A recovering lexer may have rejected a comment partway through
        // its bytes. Only strict imports can trust the original text alone.
        if (!scanned)
            return true;
        const auto* token = scanned->token_at(unsigned(line + 1), unsigned(indent + 1));
        return token && token->kind == TokenKind::comment;
    }
    bool blank(size_t line) const {
        return lines[line].find_first_not_of(" \t") == std::string_view::npos;
    }
    std::string block(size_t first, size_t end, size_t indent) const {
        std::string doc;
        for (auto line = first; line < end; ++line) {
            auto text = lines[line].substr(indent + marker.size());
            if (text.starts_with(' '))
                text.remove_prefix(1);
            if (line != first)
                doc += '\n';
            doc += text;
        }
        return doc;
    }

  public:
    DocComments(std::string_view text, const Document* root) : scanned(root) {
        if (text.starts_with("\xef\xbb\xbf"))
            text.remove_prefix(3);
        while (!text.empty()) {
            const auto end = text.find_first_of("\r\n");
            lines.push_back(text.substr(0, end));
            if (end == text.npos)
                break;
            const bool crlf = text.substr(end).starts_with("\r\n");
            text.remove_prefix(end + (crlf ? 2 : 1));
        }
    }
    std::string before(const Span& at) const {
        const auto end = static_cast<size_t>(at.line - 1);
        if (end >= lines.size())
            return {};
        auto first = end;
        const auto indent = at.column - 1;
        while (first > 0 && comment(first - 1, indent))
            --first;
        return block(first, end, indent);
    }
    std::string header() const {
        size_t first = 0;
        while (first < lines.size() && blank(first))
            ++first;
        auto end = first;
        while (end < lines.size() && comment(end, 0))
            ++end;
        if (end < lines.size() && !blank(end))
            return {};
        return block(first, end, 0);
    }
};
Position after(const Span& at, std::string_view word) {
    return {at.line, at.column + scalar_width(word), at.utf16_column + utf16_width(word)};
}
} // namespace

class Index::Declarations {
    Index& index;
    DocComments docs;
    std::string module;
    bool root;

    struct Scope {
        unsigned from, until, depth;
        std::map<std::string, Id, std::less<>> equations;
        std::set<std::string> dimensions;
    };
    void parameter(Scope& scope, const E& name, std::string signature, Role role) {
        if (!name || name->text == "_" || name->text == "true" || name->text == "false")
            return;
        const auto& at = name->at;
        index.add({name->text,
                   {},
                   std::move(signature),
                   {},
                   role,
                   at,
                   at.position(),
                   after(at, name->text),
                   scope.from,
                   scope.until,
                   scope.depth});
    }
    void pattern(Scope& scope, const E& x) {
        if (!x)
            return;
        if (x->kind == Syntax::record) {
            for (const auto& child : x->args)
                pattern(scope, child);
        } else if (sem::calls(x, "∷")) {
            const auto& name = x->args[1];
            if (name && name->kind == Syntax::name)
                parameter(scope, name, render(x), Role::parameter);
            const auto& form = x->args[2];
            if (form->kind != Syntax::bracket)
                return;
            for (size_t j = 0; j < form->labels.size(); ++j) {
                const auto& dim = form->args[j + 1];
                if (!form->labels[j].empty() && dim->kind == Syntax::name &&
                    scope.dimensions.insert(dim->text).second)
                    parameter(scope, dim, dim->text, Role::dimension);
            }
        } else if (x->kind == Syntax::name || x->kind == Syntax::form_parameter ||
                   x->kind == Syntax::residual)
            parameter(scope, x, render(x), Role::parameter);
    }
    void equation(Scope& scope, const Stmt& s) {
        auto signature = (s.left ? render(s.left) + " " : "") + s.name + " " + render(s.right);
        if (s.effect)
            signature = "⎕ " + signature;
        if (s.gpu)
            signature = "▦ " + signature;
        auto& first = scope.equations[s.name];
        auto key = first ? index.doc.symbols[first - 1].key : std::string{};
        auto id =
            index.add({s.name, std::move(key), std::move(signature), docs.before(s.at), Role::equation,
                       s.name_at, s.at.position(), s.end, s.at.line, scope.until, scope.depth, s.shared});
        if (!first)
            first = id;
        if (s.shared)
            index.exports.try_emplace(module + "." + s.name, first);
        if (!root)
            return;
        Scope body{s.at.line, s.end.line, scope.depth + 1};
        pattern(body, s.left);
        pattern(body, s.right);
        if (s.name == "Main" && s.shared && s.effect && !s.left) {
            const auto& env = sem::calls(s.right, "∷") ? s.right->args[1] : s.right;
            if (env && env->kind == Syntax::name)
                index.launch_parameter = index.find(env->at);
        }
        block(body, s.body);
    }
    void block(Scope& scope, const Block& statements) {
        for (const auto& s : statements) {
            if (!root && !s.shared)
                continue;
            if (s.kind == Statement::equation)
                equation(scope, s);
            else if (s.kind == Statement::definition && s.name != "_") {
                const auto role =
                    Token{TokenKind::name, s.name_at, s.name}.verb() ? Role::equation : Role::value;
                const auto id = index.add({s.name,
                                           {},
                                           s.name,
                                           docs.before(s.at),
                                           role,
                                           s.name_at,
                                           s.at.position(),
                                           s.end,
                                           s.at.line,
                                           scope.until,
                                           scope.depth,
                                           s.shared});
                if (s.shared)
                    index.exports.try_emplace(module + "." + s.name, id);
            } else if (s.kind == Statement::bind_tag) {
                Scope bound{s.at.line, scope.until, scope.depth};
                pattern(bound, s.left);
            } else if (s.kind == Statement::test) {
                Scope test{s.at.line, s.end.line, scope.depth + 1};
                block(test, s.body);
            }
        }
    }

  public:
    Declarations(Index& owner, const Source& source, std::string_view name, bool local)
        : index(owner), docs(source.text, local ? &owner.doc : nullptr), module(name), root(local) {
        if (root)
            return;
        auto stem = module.substr(module.rfind('/') + 1);
        Span at{source.file};
        const auto id = index.add({stem, source.file + "#module", stem, docs.header(), Role::module, at,
                                   at.position(), at.position(), 1, UINT32_MAX, 0, true});
        index.exports.emplace(module, id);
    }
    void run(const Block& statements) {
        Scope top{1, UINT32_MAX, 0};
        block(top, statements);
    }
};

void Index::declarations(const Source& source, const Block& block, std::string_view module, bool root) {
    Declarations(*this, source, module, root).run(block);
}
} // namespace hap::analysis
