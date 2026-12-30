namespace gallery {
struct LightMap {
    int width, height;
    std::vector<int> levels;
    int total = 0;
    uint8_t threshold(int index) const {
        return levels[index] * int(levels.size()) >= total ? 255 : 0;
    }
};

struct GrayFrame {
    int width, height;
    std::span<const uint8_t> pixels;
    LightMap preview() const {
        int w = width / 2, h = height / 2;
        LightMap map{w, h, std::vector<int>(w * h)};
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                size_t i = 2 * (y * width + x);
                int level = pixels[i] + pixels[i + 1] + pixels[i + width] + pixels[i + width + 1];
                map.levels[y * w + x] = level;
                map.total += level;
            }
        return map;
    }
};

class PgmReader {
    const uint8_t* cursor;
    int dimension(char delimiter) {
        int v = 0;
        while (*cursor != delimiter)
            v = 10 * v + *cursor++ - '0';
        ++cursor;
        return v;
    }

  public:
    explicit PgmReader(const uint8_t* bytes) : cursor(bytes) {}
    GrayFrame next() {
        cursor += 3;
        int w = dimension(' '), h = dimension('\n');
        cursor += 4;
        auto pixels = std::span(cursor, size_t(w * h));
        cursor += pixels.size();
        return {w, h, pixels};
    }
};

class ContactSheet {
    int width = 0, height = 0;
    std::string pixels;

  public:
    void place(int slot, const LightMap& map) {
        if (pixels.empty()) {
            width = map.width * 4;
            height = map.height * 4;
            pixels.resize(width * height);
        }
        int origin = (slot / 4) * map.height * width + (slot % 4) * map.width;
        for (int y = 0; y < map.height; y++)
            for (int x = 0; x < map.width; x++)
                pixels[origin + y * width + x] = char(map.threshold(y * map.width + x));
    }
    Output encode() const {
        return "P5\n" + std::to_string(width) + " " + std::to_string(height) + "\n255\n" + pixels;
    }
};
} // namespace gallery

static Output image(const Data* d) {
    gallery::PgmReader input(d->raw);
    gallery::ContactSheet sheet;
    for (int slot = 0; slot < 16; ++slot)
        sheet.place(slot, input.next().preview());
    return sheet.encode();
}
