typedef struct {
    uint16_t from, to, closed;
} TripRequest;
typedef struct {
    const uint8_t* cursor;
} TimetableReader;
typedef struct {
    int n;
    uint16_t* links;
} TransitMap;
typedef struct {
    TransitMap map;
    uint16_t *parent, *queue;
} Planner;
typedef struct {
    TripRequest request;
    int start, size;
} CachedTrip;
typedef struct {
    Planner planner;
    CachedTrip cache[64];
    Output manifest;
} JourneyService;

static uint16_t timetable_word(TimetableReader* input) {
    const uint8_t* p = input->cursor;
    input->cursor += 2;
    return (uint16_t)(p[0] | (p[1] << 8));
}
static TripRequest timetable_next(TimetableReader* input) {
    TripRequest q;
    q.from = timetable_word(input);
    q.to = timetable_word(input);
    q.closed = timetable_word(input);
    return q;
}
static TransitMap network_load(TimetableReader* input) {
    int n = timetable_word(input);
    TransitMap map = {n, allocate(4 * n, sizeof(uint16_t))};
    for (int i = 0; i < 4 * n; i++)
        map.links[i] = timetable_word(input);
    return map;
}

static int planner_trace(Planner* p, uint16_t v) {
    int n = 0;
    for (;;) {
        p->queue[n++] = v;
        if (p->parent[v] == v)
            return n;
        v = p->parent[v];
    }
}
static int planner_route(Planner* p, TripRequest q) {
    if (q.from == q.closed || q.to == q.closed)
        return 0;
    memset(p->parent, 255, p->map.n * sizeof(uint16_t));
    int head = 0, tail = 0;
    p->queue[tail++] = q.from;
    p->parent[q.from] = q.from;
    while (head < tail) {
        uint16_t v = p->queue[head++];
        if (v == q.to)
            return planner_trace(p, v);
        for (int i = 4 * v; i < 4 * v + 4; i++) {
            uint16_t next = p->map.links[i];
            if (next == q.closed || p->parent[next] != UINT16_MAX)
                continue;
            p->parent[next] = v;
            p->queue[tail++] = next;
        }
    }
    return 0;
}
static void manifest_word(Output* out, uint16_t value) {
    push(out, (uint8_t)value);
    push(out, (uint8_t)(value >> 8));
}

static void journey_serve(JourneyService* s, TripRequest q) {
    int slot = (31 * q.from + 7 * q.to + q.closed) % 64;
    CachedTrip* hit = &s->cache[slot];
    Output* out = &s->manifest;
    if (hit->size && hit->request.from == q.from && hit->request.to == q.to &&
        hit->request.closed == q.closed) {
        // push may grow the output. Re-read the buffer for each cached byte.
        for (int i = 0; i < hit->size; i++)
            push(out, out->bytes[hit->start + i]);
        return;
    }
    int count = planner_route(&s->planner, q);
    int start = out->size;
    manifest_word(out, q.from);
    manifest_word(out, q.to);
    manifest_word(out, q.closed);
    manifest_word(out, (uint16_t)count);
    while (count)
        manifest_word(out, s->planner.queue[--count]);
    *hit = (CachedTrip){q, start, out->size - start};
}

static Output graph(const Data* d) {
    TimetableReader input = {d->raw};
    JourneyService service = {0};
    TransitMap map = network_load(&input);
    service.planner = (Planner){map, allocate(map.n, sizeof(uint16_t)), allocate(map.n, sizeof(uint16_t))};
    while (input.cursor < d->raw + d->na)
        journey_serve(&service, timetable_next(&input));
    free(map.links);
    free(service.planner.parent);
    free(service.planner.queue);
    return service.manifest;
}
