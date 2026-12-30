typedef struct {
    const uint8_t* next;
    const uint8_t* end;
} LogReader;
typedef struct {
    int severity, id;
    const uint8_t* message;
    int length;
} LogEvent;
typedef struct {
    uint8_t seen[20000];
} RetryIndex;
typedef struct {
    int kept, filtered, duplicates;
} LogStats;
typedef struct {
    RetryIndex retries;
    LogStats stats;
} EventGateway;
typedef struct {
    Output out;
} EventWriter;

static LogEvent log_read(LogReader* reader) {
    const uint8_t* row = reader->next;
    const uint8_t* end = memchr(row, '\n', reader->end - row);
    int id = 0;
    for (int i = 2; i < 6; i++)
        id = id * 10 + row[i] - '0';
    reader->next = end + 1;
    LogEvent event = {row[0], id, row + 7, (int)(end - row - 7)};
    return event;
}

static int retry_first(RetryIndex* retries, LogEvent e) {
    int key = e.id + (e.severity == 'E' ? 10000 : 0);
    if (retries->seen[key])
        return 0;
    retries->seen[key] = 1;
    return 1;
}

static void event_redact(EventWriter* writer, const uint8_t* data, int n) {
    for (int i = 0; i < n; i++) {
        uint8_t c = data[i];
        if (c >= '0' && c <= '9')
            c = '*';
        else if (c == '\t') {
            push(&writer->out, '\\');
            c = 't';
        } else if (c == '"' || c == '\\')
            push(&writer->out, '\\');
        push(&writer->out, c);
    }
}

static void event_write(EventWriter* writer, LogEvent e) {
    rowf(&writer->out, "{\"id\":%d,\"level\":\"%c\",\"msg\":\"", e.id, e.severity);
    event_redact(writer, e.message, e.length);
    append_bytes(&writer->out, "\"}\n", 3);
}

static Output event_finish(EventWriter* writer, LogStats stats) {
    rowf(&writer->out, "{\"kept\":%d,\"filtered\":%d,\"duplicates\":%d}\n", stats.kept, stats.filtered,
         stats.duplicates);
    return writer->out;
}

static Output gateway_publish(EventGateway* gateway, LogReader reader) {
    EventWriter writer = {0};
    while (reader.next < reader.end) {
        LogEvent e = log_read(&reader);
        if (e.severity != 'W' && e.severity != 'E')
            gateway->stats.filtered++;
        else if (!retry_first(&gateway->retries, e))
            gateway->stats.duplicates++;
        else {
            event_write(&writer, e);
            gateway->stats.kept++;
        }
    }
    return event_finish(&writer, gateway->stats);
}

static Output serialization(const Data* d) {
    LogReader reader = {d->raw, d->raw + d->na};
    EventGateway gateway = {0};
    return gateway_publish(&gateway, reader);
}
