#pragma once
#include <stdbool.h>
#include <string.h>

typedef struct {
    int priority;
    char state[9];
} Filter;

static inline bool valid_filter(const Filter* filter) {
    return filter->priority >= 1 && filter->priority <= 5 &&
           (!strcmp(filter->state, "open") || !strcmp(filter->state, "claimed") ||
            !strcmp(filter->state, "resolved"));
}

static inline bool accepts(Filter rule, Filter event) {
    return rule.priority <= event.priority && !strcmp(rule.state, event.state);
}
