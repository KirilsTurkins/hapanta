#pragma once

#include "x64/encoder.hpp"
#include "x64/host_call.hpp"
#include "x64/value_plan.hpp"
#include <string_view>

namespace hap::x64::value_code {
// The common path preserves RCX and RDX up to the last guard. Every
// miss then reaches one shared copy of the full primitive at this site.
class Access : public Encoder {
    const bool scalar_fields;
    void field_spelling(std::string_view key, size_t advance);
    void observe(const Step& step);
    void projected(const Step& step);
    void element(const Step& step);
    void digits(const Step& step);
    void digit_payload(bool query);
    struct DigitEdge {
        size_t path, padded, invalid, loop;
        unsigned limit;
        uint8_t offset;
    };
    std::vector<DigitEdge> digit_edges;
    void interval(const Step& step);
    void literal_element(const Step& step);
    void spelling(const Step& step);
    std::vector<size_t> check_span(const Guarded& source);
    void span_address(const Guarded& source);
    struct WordTest;
    std::vector<size_t> compare_words(const Guarded& source, std::span<WordTest> words, bool membership);
    void choices(const Step& step);
    void binding_tag(std::vector<size_t>& other);
    void binding(const Step& step, std::vector<size_t>& other);
    void parameter(const Step& step, std::vector<size_t>& other);

  protected:
    Access(obj::Image& image, bool scalar) : Encoder(image), scalar_fields(scalar) {}
    // The expression emitter uses RCX, RDX, R8 and R9 for its working
    // operands. Only the public call boundary depends on the host. Pinned
    // values must survive calls, so never pin RSI or RDI on System V.
    static constexpr unsigned env_reg = host_call::sysv ? 14 : 6;
    static constexpr unsigned space_reg = host_call::sysv ? 15 : 7;
    static constexpr uint8_t space_rex = space_reg >= 8 ? 0x49 : 0x48;
    void receive_inputs();
    void send_inputs();
    void invoke(const std::string& symbol) {
        send_inputs();
        call(symbol);
    }
    size_t extended_reads = 0, vector_reads = 0;
    enum class Recovery { primitive, complete, paired };
    struct Slow {
        const Step* step;
        std::vector<size_t> branches;
        size_t resume;
        Recovery recovery = Recovery::primitive;
    };
    struct FormCheck {
        size_t branch, resume;
        bool left;
    };
    std::vector<FormCheck> form_checks;
    std::vector<Slow> slow;
    std::vector<size_t> failures;
    void static_operand(unsigned reg, const ir::Arg& value);
    void frame_access(const Step& step, unsigned base);
    void member(const Step& step, bool paired = false);
    void guard(const Step& step);
    void finish_digits();
    void dispatch_spellings(const Steps& steps, std::span<struct SpellingCase> run);
    void byte_test(const Step& step);
    void arithmetic(std::string_view op, uint8_t tag);
    void record(const Step& step);
    void inline_entry(const Step& step, unsigned base);
    void change_depth(int delta);
    void predicate(const Step& step, unsigned base);
    void direct_call(const Step& step);
    void test_result(Tag tag);
};

struct ValueReport;
bool emit_leaf(obj::Image&, const std::string&, const ir::Function&, const Steps&, bool scalar,
               const ValueReport&, ir::Arg& literal);
} // namespace hap::x64::value_code
