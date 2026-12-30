#include "storage/postgres/wire.hpp"
#include "common/decimal.hpp"
#include "storage/values.hpp"
#include "standard/data/unicode.hpp"

#include <cmath>

namespace hap::rt::lib::db::pg {
namespace {
using namespace std::chrono;
template <class T> T numeric(View input) {
    T value{};
    expect(parse_decimal(input, value), "bindingFailed");
    return value;
}
V value(uint32_t type, View input) {
    switch (type) {
    case 16:
        expect(input == "t" || input == "f");
        return flag(input == "t");
    case 20:
    case 21:
    case 23:
    case 26:
        return integer(numeric<int64_t>(input));
    case 700:
    case 701: {
        auto n = numeric<double>(input);
        return stored(Kind::f64, Doubles{n});
    }
    case 17: {
        expect(input.starts_with("\\x") && input.size() % 2 == 0, "bindingFailed");
        std::string raw;
        raw.reserve((input.size() - 2) / 2);
        for (size_t i = 2; i < input.size(); i += 2) {
            auto a = hex_digit(input[i]), b = hex_digit(input[i + 1]);
            expect(a >= 0 && b >= 0, "bindingFailed");
            raw += static_cast<char>(16 * a + b);
        }
        return bytes(raw);
    }
    case 2278:
        return unit();
    case 18:
    case 19:
    case 25:
    case 1042:
    case 1043:
    case 114:
    case 3802:
    case 2950:
        expect(invalid_utf8(input) == input.npos && input.find('\0') == input.npos, "bindingFailed");
        return text(std::string(input));
    default:
        throw Error("unsupportedType");
    }
}
void bind(Packet& parse, Packet& values, const V& item) {
    if (item.kind == Kind::flag && item.scalar() && !item.form) {
        parse.u32(16);
        values.sized(truth(item) ? "t" : "f");
        return;
    }
    auto data = local::parameter(item);
    switch (data.index()) {
    case 0:
        parse.u32(0);
        values.u32(UINT32_MAX);
        break;
    case 1:
        parse.u32(20);
        values.sized(std::to_string(local::number(data)));
        break;
    case 2: {
        char string[64];
        auto out = std::to_chars(string, string + sizeof(string), std::get<double>(data));
        expect(out.ec == std::errc{}, "bindingFailed");
        parse.u32(701);
        values.sized({string, static_cast<size_t>(out.ptr - string)});
        break;
    }
    case 3:
        parse.u32(25);
        values.sized(std::get<std::string>(data));
        break;
    case 4: {
        auto& binary = std::get<local::Blob>(data);
        expect(binary.size() < maximum / 2, "limit");
        constexpr char hex[] = "0123456789abcdef";
        std::string encoded = "\\x";
        encoded.reserve(2 + binary.size() * 2);
        for (auto v : binary) {
            encoded += hex[v >> 4];
            encoded += hex[v & 15];
        }
        parse.u32(17);
        values.sized(encoded);
        break;
    }
    default:
        throw Error("bindingFailed");
    }
}
Packet prepare(const std::string& sql, const Cells& params, bool user) {
    expect(params.size() <= 4096, "limit");
    auto count = static_cast<uint16_t>(params.size());
    Packet query, values, describe, execute, out;
    query.byte(0);
    query.text(substitute(sql, true, user));
    query.u16(count);
    values.byte(0);
    values.byte(0);
    values.u16(0);
    values.u16(count);
    for (auto& item : params)
        bind(query, values, item);
    values.u16(0);
    describe.byte('P');
    describe.byte(0);
    execute.byte(0);
    execute.u32(0);
    out.message('P', query.data);
    out.message('B', values.data);
    out.message('D', describe.data);
    out.message('E', execute.data);
    out.message('S');
    return out;
}
Error classify(View response) {
    Fields fields{response};
    View state;
    while (auto tag = fields.byte()) {
        auto field = fields.text();
        if (tag == 'C')
            state = field;
    }
    // Never return server messages. They may contain parameter values.
    if (state.starts_with("23") || state == "42P07")
        return Error("conflict");
    if (state == "40001" || state == "40P01" || state == "55P03")
        return Error("busy");
    if (state == "42P01")
        return Error("missingTable");
    if (state == "42501")
        return Error("denied");
    if (state.starts_with("08"))
        return Error("unavailable");
    if (state == "57014")
        return Error("timeout");
    if (state.starts_with("22"))
        return Error("bindingFailed");
    return Error("statementFailed");
}
struct Connection {
    Wire wire;
    char state = 'I';
    bool pending = false;
    explicit Connection(const std::string& config) {
        Enter scope(context);
        context.deadline = std::min(context.deadline, Monotonic::now() + seconds(15));
        try {
            authenticate(wire, Profile(config));
        } catch (const net::Error&) {
            throw Error("unavailable");
        } catch (const std::invalid_argument&) {
            throw Error("invalidProfile");
        }
    }
    void close() noexcept {
        wire.link.reset();
        pending = false;
    }
    void final(const Frame& frame) {
        expect(frame.type == 'Z' && frame.body.size() == 1);
        state = frame.body[0];
        expect(state == 'I' || state == 'T' || state == 'E');
        pending = false;
    }
    void drain() noexcept {
        if (!pending)
            return;
        try {
            Enter scope(context);
            context.deadline = std::min(context.deadline, Monotonic::now() + seconds(2));
            while (pending) {
                auto frame = wire.receive();
                if (frame.type == 'Z')
                    final(frame);
            }
        } catch (...) {
            close();
        }
    }
    Frame next() {
        expect(wire.link && pending, "unavailable");
        auto frame = wire.receive();
        if (frame.type == 'E') {
            final(wire.receive());
            throw classify(frame.body);
        }
        return frame;
    }
    ~Connection() {
        if (!wire.link || pending)
            return;
        try {
            Enter scope(context);
            context.deadline = std::min(context.deadline, Monotonic::now() + milliseconds(100));
            Packet terminate;
            terminate.message('X');
            wire.send(terminate);
            wire.link->finish();
        } catch (...) {
        }
    }
};
struct Rows final : Cursor {
    std::shared_ptr<Connection> session;
    std::vector<uint32_t> types;
    int64_t affected_rows = 0;
    bool complete = false;
    explicit Rows(std::shared_ptr<Connection> port) : session(std::move(port)) {}
    void finish(const Frame& command) {
        expect(command.type == 'C');
        Fields fields{command.body};
        auto label = fields.text();
        fields.end();
        if (label.starts_with("INSERT ") || label.starts_with("UPDATE ") || label.starts_with("DELETE "))
            affected_rows = numeric<int64_t>(label.substr(label.rfind(' ') + 1));
        session->final(session->next());
        complete = true;
    }
    void start(const Packet& query) {
        expect(!session->pending, "cursorActive");
        expect(bool(session->wire.link), "unavailable");
        session->pending = true;
        session->wire.send(query);
        expect(session->next().type == '1');
        expect(session->next().type == '2');
        auto result = session->next();
        if (result.type == 'n') {
            finish(session->next());
            return;
        }
        expect(result.type == 'T');
        Fields data{result.body};
        auto n = data.u16();
        expect(n && n <= 2048);
        for (size_t i = 0; i < n; ++i) {
            columns.emplace_back(data.text());
            data.take(6);
            types.push_back(data.u32());
            data.take(6);
            expect(data.u16() == 0);
        }
        data.end();
    }
    bool fetch(Cells& output) override {
        if (complete)
            return false;
        Enter scope(context);
        context.deadline = std::min(context.deadline, Monotonic::now() + seconds(35));
        try {
            auto frame = session->next();
            if (frame.type == 'C') {
                finish(frame);
                return false;
            }
            expect(frame.type == 'D');
            Fields data{frame.body};
            expect(data.u16() == types.size());
            output.clear();
            output.reserve(types.size());
            for (auto type : types) {
                auto n = data.u32();
                output.push_back(n == UINT32_MAX ? unit() : value(type, data.take(n)));
            }
            data.end();
            return true;
        } catch (const net::Error&) {
            session->close();
            throw Error("unavailable");
        }
    }
    int64_t affected() const override {
        return affected_rows;
    }
    ~Rows() override {
        if (!complete)
            session->drain();
    }
};
struct Postgres final : Engine {
    std::shared_ptr<Connection> session;
    explicit Postgres(const std::string& service) : session(std::make_shared<Connection>(service)) {}
    bool connected() const override {
        return bool(session->wire.link);
    }
    bool active() const override {
        return session->state != 'I';
    }
    bool failed() const override {
        return session->state == 'E' || !connected();
    }
    bool shared() const override {
        return true;
    }
    bool contains(const std::string& name) override {
        return !query("SELECT 1 FROM information_schema.tables WHERE table_schema=current_schema() "
                      "AND table_name=? LIMIT 1",
                      {text(name)})
                    .empty();
    }
    void verify() override {
        expect(query("SELECT 1").size() == 1, "integrityFailed");
    }
    void backup(const std::string& path) override {
        pg::backup(*this, path);
    }
    void restore(SnapshotSource& source, const Schema& schema) override {
        pg::restore(*this, source, schema);
    }
    std::unique_ptr<Cursor> statement(const std::string& sql, const Cells& params, bool user) override {
        auto packet = prepare(sql, params, user);
        auto result = std::make_unique<Rows>(session);
        Enter scope(context);
        context.deadline = std::min(context.deadline, Monotonic::now() + seconds(35));
        try {
            result->start(packet);
        } catch (const net::Error&) {
            session->close();
            throw Error("unavailable");
        } catch (const Cancelled&) {
            session->close();
            if (sql == "COMMIT")
                throw Error("indeterminate");
            throw;
        }
        return result;
    }
};
} // namespace
} // namespace hap::rt::lib::db::pg

namespace hap::rt::lib::db {
std::shared_ptr<Engine> postgres_engine(const std::string& service, bool) {
    return std::make_shared<pg::Postgres>(service);
}
} // namespace hap::rt::lib::db
