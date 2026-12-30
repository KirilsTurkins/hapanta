#include "transform/loops/lines.hpp"

namespace hap::transform::loops::lines {
namespace {
using Op = ByteSpan::Kind;
struct Stream {
    Builder emit;
    const Index& index;
    const Filter& filter;
    const Join& output;
    Buffer bytes, sink, seen;
    Ref count = 0, rejected = 0, repeated = 0, cursor = 0;
    unsigned required = 0;

    void allocate(Input input) {
        bytes = emit.array(std::move(input), Type::u8);
        for (auto digit : filter.key)
            required = std::max(required, digit.position + 1);
        unsigned fixed = 0, variable = 0, trailer = 0;
        for (auto& segment : output.body) {
            required = std::max(required, segment.offset + segment.length);
            fixed += unsigned(segment.text.size()) + segment.length;
            if (segment.kind == Part::Kind::expand)
                variable += 2;
        }
        for (auto& segment : output.footer)
            trailer += unsigned(segment.text.size()) + 10;
        auto scale = variable + (fixed + required) / (required + 1);
        require(scale > 0 && scale <= 255);
        sink = emit.space(Type::u8, bytes.size, scale, trailer);
        seen = emit.space(Type::u8, filter.radix * unsigned(filter.accept.size()));
        auto zero = emit.constant(0);
        count = emit.local(zero);
        rejected = emit.local(zero);
        repeated = emit.local(zero);
        cursor = emit.local(zero);
    }
    void increment(Ref value) {
        emit.assign(value, emit.add(value, emit.constant(1)));
    }
    void append(const std::vector<Part>& parts, Ref first = 0, Ref last = 0) {
        auto at = cursor;
        using Kind = Part::Kind;
        for (auto& field : parts) {
            switch (field.kind) {
            case Kind::literal:
                if (!field.text.empty()) {
                    ByteSpan op{Op::literal};
                    op.text = field.text;
                    at = emit.span(std::move(op), {}, sink, at);
                }
                break;
            case Kind::copy: {
                auto from = emit.add(first, emit.constant(field.offset));
                at =
                    emit.span({Op::copy}, bytes, sink, from, emit.add(from, emit.constant(field.length)), at);
                break;
            }
            case Kind::expand: {
                auto from = emit.add(first, emit.constant(field.offset));
                at = emit.span(output.rewrite.mapping, bytes, sink, from, last, at);
                break;
            }
            default:
                at = emit.span({Op::decimal}, {}, sink, at,
                               field.kind == Kind::count      ? count
                               : field.kind == Kind::filtered ? rejected
                                                              : repeated);
            }
        }
        emit.assign(cursor, at);
    }

    Ref key(Ref pos, Ref group) {
        auto value = emit.constant(0);
        for (auto d : filter.key) {
            auto raw = emit.read(bytes, emit.add(pos, emit.constant(d.position)));
            auto digit = emit.unary(Code::narrow8, emit.sub(raw, emit.constant(d.zero)));
            value = emit.add(value, emit.mul(digit, emit.constant(d.coefficient)));
        }
        // The lower digits must stay within their radix for the
        // compressed leading-byte numbering to preserve equality.
        emit.check(emit.cmp(Code::lt, value, emit.constant(filter.radix)));
        return emit.add(value, emit.mul(group, emit.constant(filter.radix)));
    }
    LoopPlan compile(Input input) {
        allocate(std::move(input));
        auto zero = emit.constant(0);
        auto pos = emit.local(zero);
        emit.check(bytes.size);
        emit.repeat();
        emit.leave(emit.cmp(Code::equal, pos, bytes.size));
        ByteSpan delimiter{Op::find};
        delimiter.delimiter = index.delimiter;
        auto stop = emit.span(std::move(delimiter), bytes, {}, pos);
        emit.check(emit.cmp(Code::lt, stop, bytes.size));
        auto leading = emit.read(bytes, pos);
        auto group = emit.constant(-1);
        for (unsigned i = 0; i < filter.accept.size(); ++i) {
            auto match = emit.cmp(Code::equal, leading, emit.constant(filter.accept[i]));
            group = emit.choose(match, emit.constant(i), group);
        }
        emit.when(emit.cmp(Code::ge, group, zero));
        emit.check(emit.cmp(Code::ge, emit.sub(stop, pos), emit.constant(required)));
        auto code = key(pos, group);
        emit.when(emit.read(seen, code));
        increment(repeated);
        emit.otherwise();
        emit.write(seen, code, emit.constant(1));
        append(output.body, pos, stop);
        increment(count);
        emit.end();
        emit.otherwise();
        increment(rejected);
        emit.end();
        emit.assign(pos, emit.add(stop, emit.constant(1)));
        emit.again();
        append(output.footer);
        emit.vector_result(sink, cursor);
        auto plan = emit.finish();
        plan.description = "stable distinct rows with byte expansion";
        return plan;
    }
};
} // namespace
LoopPlan analyze(const ProgramGraph& graph, const Scope& root, Node answer) {
    require(answer.is("hp_call") && answer[1].is("hp_call") && answer[2].is("hp_call"));
    auto read = answer[1], choose = answer[2];
    require(!read[1] && !choose[1] && choose[2] == read);
    auto index = delimiters(graph, read[0].resolve());
    auto filter = selection(graph, index, choose[0].resolve());
    auto join = pattern(graph, index, filter, answer[0].resolve());
    return Stream{{}, index, filter, join, {}, {}, {}}.compile(formal(read[2], root));
}
} // namespace hap::transform::loops::lines
