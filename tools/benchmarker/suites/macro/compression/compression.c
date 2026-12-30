typedef struct {
    const uint8_t* data;
    int length;
} ArchiveFile;
typedef struct {
    Output bytes;
    int start, next;
} BackupWriter;
typedef struct {
    const uint8_t *offsets, *payload;
    int count;
} BackupReader;

static void backup_encode_block(Output* dst, const uint8_t* src) {
    uint8_t pairs[256];
    int used = 0;
    for (int i = 0; i < 128;) {
        int end = i + 1;
        while (end < 128 && src[end] == src[i])
            ++end;
        pairs[used++] = (uint8_t)(end - i);
        pairs[used++] = src[i];
        i = end;
    }
    if (used < 128) {
        push(dst, (uint8_t)(used / 2));
        append_bytes(dst, pairs, used);
    } else {
        push(dst, 0);
        append_bytes(dst, src, 128);
    }
}

static int backup_decode_block(const uint8_t* src, uint8_t* dst) {
    int count = src[0];
    if (count == 0) {
        memcpy(dst, src + 1, 128);
        return 129;
    }
    int pos = 0;
    for (int i = 0; i < count; i++) {
        int length = src[1 + 2 * i];
        if (pos + length > 128)
            exit(5);
        memset(dst + pos, src[2 + 2 * i], length);
        pos += length;
    }
    if (pos != 128)
        exit(5);
    return 1 + 2 * count;
}

static BackupWriter backup_begin(int count) {
    BackupWriter w = {0};
    append_bytes(&w.bytes, "HPA2", 4);
    push(&w.bytes, (uint8_t)count);
    push(&w.bytes, (uint8_t)(count >> 8));
    for (int i = 0; i <= count; i++)
        append_bytes(&w.bytes, "\0\0\0\0", 4);
    w.start = w.bytes.size;
    return w;
}

static void backup_add(BackupWriter* w, ArchiveFile file) {
    for (int i = 0; i < file.length; i += 128)
        backup_encode_block(&w->bytes, file.data + i);
    int end = w->bytes.size - w->start;
    uint8_t* entry = w->bytes.bytes + 6 + 4 * ++w->next;
    for (int i = 0; i < 4; i++)
        entry[i] = (uint8_t)(end >> (8 * i));
}

static BackupReader backup_open(Output bytes) {
    if (memcmp(bytes.bytes, "HPA2", 4))
        exit(5);
    int count = bytes.bytes[4] + 256 * bytes.bytes[5];
    BackupReader reader = {bytes.bytes + 6, bytes.bytes + 6 + 4 * (count + 1), count};
    return reader;
}

static uint32_t backup_offset(const BackupReader* reader, int id) {
    const uint8_t* p = reader->offsets + 4 * id;
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void backup_restore(const BackupReader* reader, int id, uint8_t* data) {
    uint32_t pos = backup_offset(reader, id);
    for (int i = 0; i < 1024; i += 128)
        pos += backup_decode_block(reader->payload + pos, data + i);
    if (pos != backup_offset(reader, id + 1))
        exit(5);
}

static Output verified_backup(const uint8_t* source, int length) {
    BackupWriter w = backup_begin(length / 1024);
    for (int i = 0; i < length; i += 1024) {
        ArchiveFile file = {source + i, 1024};
        backup_add(&w, file);
    }
    BackupReader reader = backup_open(w.bytes);
    uint8_t file[1024];
    for (int i = reader.count - 1; i >= 0; i--) {
        backup_restore(&reader, i, file);
        if (memcmp(file, source + 1024 * i, 1024))
            exit(5);
    }
    return w.bytes;
}

static Output compression(const Data* d) {
    return verified_backup(d->raw, d->na);
}
