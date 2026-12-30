#include "transform/window.hpp"

namespace hap::transform {
namespace {
bool name(const E& e, const std::string& n) {
    return e && e->kind == Syntax::name && e->text == n;
}
bool digit(const E& e, const char* text) {
    return e && e->kind == Syntax::number && e->text == text;
}
bool call(const E& x, const char* op, bool binary = true) {
    return x && x->kind == Syntax::call && x->args[0]->kind == Syntax::primitive && x->args[0]->text == op &&
           bool(x->args[1]) == binary;
}
bool iota(const E& e, const std::string& n) {
    return call(e, "⍳", false) && name(e->args[2], n);
}
} // namespace
// The proof is intentionally narrow. Check the producer, including the
// zero-row clamp, the two ranges, row-major flattening and exact reshape.
// Changing a private helper invalidates the match on the next local build.
bool window_producer(const Stmt& fn) {
    if (fn.kind != Statement::equation || fn.effect || fn.body.size() != 3 || !call(fn.left, "∷") ||
        !call(fn.right, "∷") || !name(fn.left->args[2], "ℤ"))
        return false;
    auto vector = fn.right->args[2];
    if (vector->kind != Syntax::bracket || vector->args.size() != 2 || !vector->labels[0].empty() ||
        vector->args[0]->kind != Syntax::wildcard || vector->args[1]->kind != Syntax::wildcard)
        return false;
    const auto& width = fn.left->args[1]->text;
    const auto& input = fn.right->args[1]->text;
    const auto& rows = fn.body[0];
    const auto& positions = fn.body[1];
    if (rows.kind != Statement::definition || positions.kind != Statement::definition ||
        fn.body[2].kind != Statement::result)
        return false;
    auto clamp = rows.value;
    if (!call(clamp, "⌈") || !digit(clamp->args[1], "0"))
        return false;
    auto difference = clamp->args[2];
    if (!call(difference, "-") || !name(difference->args[2], width))
        return false;
    auto plus = difference->args[1];
    if (!call(plus, "+") || !digit(plus->args[1], "1") || !call(plus->args[2], "≢", false) ||
        !name(plus->args[2]->args[2], input))
        return false;
    auto table = positions.value;
    if (!table || table->kind != Syntax::call || !iota(table->args[1], rows.name) ||
        !iota(table->args[2], width))
        return false;
    auto op = table->args[0];
    if (op->kind != Syntax::modifier || op->text != "⌜" || op->args[0]->kind != Syntax::primitive ||
        op->args[0]->text != "+")
        return false;
    auto result = fn.body[2].value;
    if (!call(result, "⍴"))
        return false;
    auto shape = result->args[1], selection = result->args[2];
    if (shape->kind != Syntax::strand || shape->args.size() != 2 || !name(shape->args[0], rows.name) ||
        !name(shape->args[1], width) || selection->kind != Syntax::bracket || selection->args.size() != 2 ||
        !selection->labels[0].empty() || !name(selection->args[0], input))
        return false;
    auto list = selection->args[1];
    return call(list, ",", false) && name(list->args[2], positions.name);
}

void fixed_window(ir::Kernel& k, unsigned width) {
    k.width = width;
    k.algorithm = ir::Algorithm::window;
    k.nodes.push_back({ir::Op::right});
    k.result = 0;
    for (unsigned i = 1; i < width; ++i) {
        const auto item = static_cast<unsigned>(k.nodes.size());
        k.nodes.push_back({ir::Op::right, 0, 0, i});
        k.nodes.push_back({ir::Op::add, k.result, item});
        k.result = item + 1;
    }
    k.sites.resize(k.nodes.size());
}
} // namespace hap::transform
