namespace backup {
using Bytes = std::span<const uint8_t>;

struct BlockCodec {
    static void encode(Output& out, Bytes data) {
        uint8_t pairs[256];
        int used = 0;
        for (size_t i = 0; i < data.size();) {
            size_t end = i + 1;
            while (end < data.size() && data[end] == data[i])
                ++end;
            pairs[used++] = uint8_t(end - i);
            pairs[used++] = data[i];
            i = end;
        }
        if (used < 128) {
            out.push_back(char(used / 2));
            append_bytes(&out, pairs, used);
        } else {
            out.push_back(0);
            append_bytes(&out, data.data(), 128);
        }
    }
    static Bytes decode(Bytes src, uint8_t* dst) {
        int runs = src.front();
        if (!runs) {
            std::copy_n(src.data() + 1, 128, dst);
            return src.subspan(129);
        }
        int count = 0;
        for (int i = 0; i < runs; i++) {
            int n = src[1 + 2 * i];
            if (count + n > 128)
                exit(5);
            std::fill_n(dst + count, n, src[2 + 2 * i]);
            count += n;
        }
        if (count != 128)
            exit(5);
        return src.subspan(1 + 2 * runs);
    }
};

class Writer {
    Output file = "HPA2";
    size_t base, entry = 10;

  public:
    explicit Writer(size_t n) : base(6 + 4 * (n + 1)) {
        file.push_back(char(n));
        file.push_back(char(n >> 8));
        file.resize(base, 0);
    }
    void add(Bytes data) {
        for (size_t i = 0; i < data.size(); i += 128)
            BlockCodec::encode(file, data.subspan(i, 128));
        auto offset = file.size() - base;
        for (int b = 0; b < 4; b++)
            file[entry++] = char(offset >> (8 * b));
    }
    Output finish() && {
        return std::move(file);
    }
};

class Reader {
    Bytes index, payload;
    size_t offset(size_t id) const {
        const auto* p = index.data() + id * 4;
        return p[0] | (p[1] << 8) | (p[2] << 16) | (size_t(p[3]) << 24);
    }

  public:
    explicit Reader(const Output& file) {
        if (!file.starts_with("HPA2"))
            exit(5);
        Bytes all(reinterpret_cast<const uint8_t*>(file.data()), file.size());
        index = all.subspan(6, 4 * (1 + all[4] + 256 * all[5]));
        payload = all.subspan(6 + index.size());
    }
    size_t count() const {
        return index.size() / 4 - 1;
    }
    std::array<uint8_t, 1024> restore(size_t id) const {
        std::array<uint8_t, 1024> result;
        auto start = offset(id);
        auto source = payload.subspan(start, offset(id + 1) - start);
        for (size_t i = 0; i < result.size(); i += 128)
            source = BlockCodec::decode(source, result.data() + i);
        if (!source.empty())
            exit(5);
        return result;
    }
};
} // namespace backup

static Output verified_backup(backup::Bytes data) {
    backup::Writer writer(data.size() / 1024);
    for (size_t i = 0; i < data.size(); i += 1024)
        writer.add(data.subspan(i, 1024));
    Output bytes = std::move(writer).finish();
    backup::Reader reader(bytes);
    for (size_t i = reader.count(); i-- > 0;) {
        auto file = reader.restore(i);
        if (!std::equal(file.begin(), file.end(), data.begin() + 1024 * i))
            exit(5);
    }
    return bytes;
}

static Output compression(const Data* d) {
    return verified_backup({d->raw, size_t(d->na)});
}
