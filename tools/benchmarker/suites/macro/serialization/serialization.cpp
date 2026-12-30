namespace logging {
struct Event {
    char severity;
    int id;
    std::string_view message;
};

class LogReader {
    std::string_view input;

  public:
    explicit LogReader(const Data& d) : input(reinterpret_cast<const char*>(d.raw), d.na) {}
    bool empty() const {
        return input.empty();
    }
    Event next() {
        auto end = input.find('\n');
        auto row = input.substr(0, end);
        input.remove_prefix(end + 1);
        int id = 0;
        std::from_chars(row.data() + 2, row.data() + 6, id);
        return {row.front(), id, row.substr(7)};
    }
};

class RetryIndex {
    std::array<bool, 20000> seen{};

  public:
    bool first(const Event& e) {
        int key = e.id + (e.severity == 'E' ? 10000 : 0);
        if (seen[key])
            return false;
        seen[key] = true;
        return true;
    }
};

struct Statistics {
    int kept = 0, filtered = 0, duplicates = 0;
};
class EventWriter {
    Output out;
    void redact(std::string_view message) {
        for (char c : message) {
            if (c >= '0' && c <= '9')
                c = '*';
            else if (c == '\t') {
                out += '\\';
                c = 't';
            } else if (c == '\\' || c == '"')
                out += '\\';
            out += c;
        }
    }

  public:
    void write(const Event& e) {
        out += "{\"id\":";
        char digits[12];
        auto last = std::to_chars(digits, digits + sizeof(digits), e.id).ptr;
        out.append(digits, last);
        out += ",\"level\":\"";
        out += e.severity;
        out += "\",\"msg\":\"";
        redact(e.message);
        out += "\"}\n";
    }
    Output finish(Statistics stats) {
        rowf(&out, "{\"kept\":%d,\"filtered\":%d,\"duplicates\":%d}\n", stats.kept, stats.filtered,
             stats.duplicates);
        return std::move(out);
    }
};

class Gateway {
    RetryIndex retries;
    Statistics stats;

  public:
    Output publish(LogReader reader) {
        EventWriter writer;
        while (!reader.empty()) {
            auto event = reader.next();
            if (event.severity != 'W' && event.severity != 'E')
                ++stats.filtered;
            else if (!retries.first(event))
                ++stats.duplicates;
            else {
                writer.write(event);
                ++stats.kept;
            }
        }
        return writer.finish(stats);
    }
};
} // namespace logging

static Output serialization(const Data* d) {
    logging::Gateway gateway;
    return gateway.publish(logging::LogReader(*d));
}
