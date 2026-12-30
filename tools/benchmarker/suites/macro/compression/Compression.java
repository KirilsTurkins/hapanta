import java.io.ByteArrayOutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.Arrays;

final class Compression {
    static final class BlockCodec {
        private final byte[] runs = new byte[256];

        void encode(ByteArrayOutputStream out, byte[] input, int start) {
            int used = 0;
            for (int i = start; i < start + 128;) {
                int end = i + 1;
                while (end < start + 128 && input[end] == input[i]) end++;
                runs[used++] = (byte) (end - i);
                runs[used++] = input[i];
                i = end;
            }
            if (used < 128) {
                out.write(used / 2);
                out.write(runs, 0, used);
            } else {
                out.write(0);
                out.write(input, start, 128);
            }
        }

        static void decode(ByteBuffer source, byte[] file, int start) {
            int runs = source.get() & 255;
            if (runs == 0) {
                source.get(file, start, 128);
                return;
            }
            int pos = start;
            while (runs-- > 0) {
                int end = pos + (source.get() & 255);
                Arrays.fill(file, pos, end, source.get());
                pos = end;
            }
            if (pos != start + 128) throw new IllegalStateException("bad frame");
        }
    }

    static final class ArchiveWriter extends ByteArrayOutputStream {
        final BlockCodec codec = new BlockCodec();
        final int base;
        int entry = 10;

        ArchiveWriter(int files) {
            super(6 + 4 * (files + 1));
            ByteBuffer.wrap(buf).order(ByteOrder.LITTLE_ENDIAN)
                .put((byte) 'H').put((byte) 'P').put((byte) 'A').put((byte) '2').putShort((short) files);
            count = base = buf.length;
        }

        void add(byte[] source, int start) {
            for (int i = 0; i < 1024; i += 128) codec.encode(this, source, start + i);
            int end = count - base;
            for (int shift = 0; shift < 32; shift += 8) buf[entry++] = (byte) (end >>> shift);
        }
    }

    record ArchiveReader(ByteBuffer input, int count) {
        static ArchiveReader open(byte[] file) {
            ByteBuffer data = ByteBuffer.wrap(file);
            if (data.getInt() != 0x48504132) throw new IllegalStateException("bad archive header");
            int count = data.order(ByteOrder.LITTLE_ENDIAN).getShort() & 65535;
            return new ArchiveReader(data, count);
        }

        private int offset(int id) {
            return 6 + 4 * (count + 1) + input.getInt(6 + 4 * id);
        }

        void restore(int id, byte[] file) {
            input.position(offset(id));
            for (int i = 0; i < 1024; i += 128) BlockCodec.decode(input, file, i);
            if (input.position() != offset(id + 1)) throw new IllegalStateException("bad file boundary");
        }
    }

    static byte[] verifiedBackup(byte[] source) {
        ArchiveWriter writer = new ArchiveWriter(source.length / 1024);
        for (int i = 0; i < source.length; i += 1024) writer.add(source, i);
        byte[] file = writer.toByteArray();
        ArchiveReader reader = ArchiveReader.open(file);
        byte[] restored = new byte[1024];
        for (int i = reader.count() - 1; i >= 0; i--) {
            reader.restore(i, restored);
            if (!Arrays.equals(restored, 0, 1024, source, 1024 * i, 1024 * (i + 1)))
                throw new IllegalStateException("backup restore mismatch");
        }
        return file;
    }

    static byte[] compression(Data d) {
        return verifiedBackup(d.raw);
    }
}
