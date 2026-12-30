#include "subscriptions.h"
#include <stdlib.h>

static bool owned_by(Watch rule, User owner) {
    return rule.owner.id == owner.id && rule.owner.tenant == owner.tenant;
}

static int find(const Subscriptions* watches, User owner, int id) {
    for (int i = 0; i < watches->count; i++) {
        const Watch* rule = &watches->rules[i];
        if (rule->id == id && owned_by(*rule, owner))
            return i;
    }
    return watches->count;
}

DeskError put_watch(Subscriptions* watches, Watch watch, bool* created) {
    int i = find(watches, watch.owner, watch.id);
    if (i >= watches->limit)
        return D_WATCH_LIMIT;
    *created = i == watches->count;
    if (*created)
        watches->count++;
    watches->rules[i] = watch;
    return D_OK;
}

DeskError lookup_watch(Subscriptions* watches, User owner, int id, bool remove, Watch* out) {
    int i = find(watches, owner, id);
    if (i == watches->count)
        return D_MISSING;
    *out = watches->rules[i];
    if (remove)
        watches->rules[i] = watches->rules[--watches->count];
    return D_OK;
}

static int compare_ids(const void* a, const void* b) {
    return *(const int*)a - *(const int*)b;
}

int matching_ids(const Subscriptions* watches, User owner, Filter event, int ids[WATCH_CAPACITY]) {
    int count = 0;
    for (int i = 0; i < watches->count; i++) {
        const Watch* rule = &watches->rules[i];
        if (owned_by(*rule, owner) && accepts(rule->filter, event))
            ids[count++] = rule->id;
    }
    qsort(ids, (size_t)count, sizeof *ids, compare_ids);
    return count;
}
