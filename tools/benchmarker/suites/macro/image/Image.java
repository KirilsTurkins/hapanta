import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;

final class Image {
    static final class PgmReader {
        final byte[] input;
        int cursor;

        PgmReader(byte[] input) { this.input = input; }

        private int dimension(int delimiter) {
            int value = 0;
            while (input[cursor] != delimiter) value = value * 10 + input[cursor++] - '0';
            cursor++;
            return value;
        }

        GrayFrame next() {
            cursor += 3;
            int width = dimension(' '), height = dimension('\n');
            cursor += 4;
            GrayFrame frame = new GrayFrame(width, height, input, cursor);
            cursor += width * height;
            return frame;
        }
    }

    record GrayFrame(int width, int height, byte[] input, int start) {
        LightMap preview() {
            int w = width / 2, h = height / 2, total = 0;
            int[] levels = new int[w * h];
            for (int y = 0; y < h; y++) {
                for (int x = 0; x < w; x++) {
                    int i = start + 2 * (y * width + x);
                    int value = (input[i] & 255) + (input[i + 1] & 255)
                        + (input[i + width] & 255) + (input[i + width + 1] & 255);
                    levels[y * w + x] = value;
                    total += value;
                }
            }
            return new LightMap(w, h, levels, total);
        }
    }

    record LightMap(int width, int height, int[] levels, int total) {
        byte threshold(int index) {
            return (byte) (levels[index] * levels.length >= total ? 255 : 0);
        }
    }

    static final class ContactSheet {
        int width, height;
        byte[] pixels;

        void place(int slot, LightMap map) {
            if (pixels == null) {
                width = 4 * map.width();
                height = 4 * map.height();
                pixels = new byte[width * height];
            }
            int origin = slot / 4 * map.height() * width + slot % 4 * map.width();
            for (int y = 0; y < map.height(); y++) {
                for (int x = 0; x < map.width(); x++) {
                    pixels[origin + y * width + x] = map.threshold(y * map.width() + x);
                }
            }
        }

        byte[] encode() {
            ByteArrayOutputStream output = new ByteArrayOutputStream(pixels.length + 32);
            String header = "P5\n" + width + " " + height + "\n255\n";
            output.writeBytes(header.getBytes(StandardCharsets.US_ASCII));
            output.writeBytes(pixels);
            return output.toByteArray();
        }
    }

    static byte[] image(Data d) {
        PgmReader reader = new PgmReader(d.raw);
        ContactSheet sheet = new ContactSheet();
        for (int i = 0; i < 16; i++) sheet.place(i, reader.next().preview());
        return sheet.encode();
    }
}
