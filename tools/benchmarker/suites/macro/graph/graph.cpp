namespace transit {
using Station = uint16_t;
struct Request {
    Station from, to, closed;
    bool operator==(const Request&) const = default;
    size_t slot() const {
        return (31 * from + 7 * to + closed) % 64;
    }
};
class Reader {
    std::span<const uint8_t> data;

  public:
    explicit Reader(const Data& d) : data(d.raw, d.na) {}
    bool empty() const {
        return data.empty();
    }
    Station word() {
        auto value = Station(data[0] | (data[1] << 8));
        data = data.subspan(2);
        return value;
    }
    Request next() {
        return {word(), word(), word()};
    }
};

class Planner {
    std::vector<std::array<Station, 4>> links;
    std::vector<Station> parent, queue;
    std::span<const Station> trace(Station v) {
        queue.clear();
        for (;;) {
            queue.push_back(v);
            if (parent[v] == v)
                break;
            v = parent[v];
        }
        std::reverse(queue.begin(), queue.end());
        return queue;
    }

  public:
    explicit Planner(Reader& reader) : links(reader.word()), parent(links.size()) {
        for (auto& row : links)
            for (auto& station : row)
                station = reader.word();
        queue.reserve(links.size());
    }
    std::span<const Station> route(Request q) {
        if (q.from == q.closed || q.to == q.closed)
            return {};
        queue.clear();
        std::fill(parent.begin(), parent.end(), UINT16_MAX);
        parent[q.from] = q.from;
        queue.push_back(q.from);
        for (size_t i = 0; i < queue.size(); i++) {
            auto v = queue[i];
            if (v == q.to)
                return trace(v);
            for (auto next : links[v]) {
                if (next == q.closed || parent[next] != UINT16_MAX)
                    continue;
                parent[next] = v;
                queue.push_back(next);
            }
        }
        return {};
    }
};

struct Itinerary {
    Request request{};
    Output encoded;
    void word(Station v) {
        encoded.push_back(char(v));
        encoded.push_back(char(v >> 8));
    }
    void replace(Request q, std::span<const Station> path) {
        encoded.clear();
        request = q;
        word(q.from);
        word(q.to);
        word(q.closed);
        word(Station(path.size()));
        for (auto v : path)
            word(v);
    }
};
class JourneyService {
    Planner planner;
    std::array<Itinerary, 64> cache;

  public:
    explicit JourneyService(Reader& input) : planner(input) {}
    const Output& serve(Request q) {
        auto& hit = cache[q.slot()];
        if (hit.encoded.empty() || hit.request != q)
            hit.replace(q, planner.route(q));
        return hit.encoded;
    }
};
} // namespace transit

static Output graph(const Data* d) {
    transit::Reader reader(*d);
    transit::JourneyService service(reader);
    Output manifest;
    while (!reader.empty())
        manifest += service.serve(reader.next());
    return manifest;
}
