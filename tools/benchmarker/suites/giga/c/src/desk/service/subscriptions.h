#pragma once
#include "../domain/watches/watch.h"
#include "../domain/failure.h"
#include <stdbool.h>

typedef struct {
    Watch rules[WATCH_CAPACITY];
    int count, limit;
} Subscriptions;

DeskError put_watch(Subscriptions* watches, Watch watch, bool* created);
DeskError lookup_watch(Subscriptions* watches, User owner, int id, bool remove, Watch* out);
int matching_ids(const Subscriptions* watches, User owner, Filter event, int ids[WATCH_CAPACITY]);
