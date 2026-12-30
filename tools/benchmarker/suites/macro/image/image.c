typedef struct {
    const uint8_t* cursor;
} PgmReader;
typedef struct {
    int width, height;
    const uint8_t* pixels;
} GrayFrame;
typedef struct {
    int width, height, total;
    int* levels;
} LightMap;
typedef struct {
    int width, height;
    uint8_t* pixels;
} ContactSheet;

static int pgm_dimension(PgmReader* input, uint8_t delimiter) {
    int number = 0;
    while (*input->cursor != delimiter)
        number = 10 * number + *input->cursor++ - '0';
    input->cursor++;
    return number;
}

static GrayFrame pgm_next(PgmReader* input) {
    input->cursor += 3;
    int width = pgm_dimension(input, ' ');
    int height = pgm_dimension(input, '\n');
    input->cursor += 4;
    GrayFrame frame = {width, height, input->cursor};
    input->cursor += width * height;
    return frame;
}

static LightMap gray_resample(GrayFrame frame) {
    int w = frame.width / 2, h = frame.height / 2;
    LightMap map = {w, h, 0, allocate(w * h, sizeof(int))};
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const uint8_t* p = frame.pixels + 2 * (y * frame.width + x);
            int gray = p[0] + p[1] + p[frame.width] + p[frame.width + 1];
            map.levels[y * w + x] = gray;
            map.total += gray;
        }
    return map;
}

static uint8_t light_threshold(const LightMap* map, int index) {
    return map->levels[index] * (map->width * map->height) >= map->total ? 255 : 0;
}

static void sheet_place(ContactSheet* sheet, int tile, LightMap map) {
    if (!sheet->pixels) {
        sheet->width = map.width * 4;
        sheet->height = map.height * 4;
        sheet->pixels = allocate(sheet->width * sheet->height, 1);
    }
    int origin = (tile / 4) * map.height * sheet->width + (tile % 4) * map.width;
    for (int y = 0; y < map.height; y++)
        for (int x = 0; x < map.width; x++)
            sheet->pixels[origin + y * sheet->width + x] = light_threshold(&map, y * map.width + x);
}

static Output sheet_encode(const ContactSheet* sheet) {
    Output result = {0};
    rowf(&result, "P5\n%d %d\n255\n", sheet->width, sheet->height);
    append_bytes(&result, sheet->pixels, sheet->width * sheet->height);
    return result;
}

static Output image(const Data* d) {
    PgmReader input = {d->raw};
    ContactSheet sheet = {0};
    for (int i = 0; i < 16; i++) {
        GrayFrame frame = pgm_next(&input);
        LightMap tile = gray_resample(frame);
        sheet_place(&sheet, i, tile);
        free(tile.levels);
    }
    Output result = sheet_encode(&sheet);
    free(sheet.pixels);
    return result;
}
