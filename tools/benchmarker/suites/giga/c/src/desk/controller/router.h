#pragma once
#include "request.h"

typedef enum { LOGIN, READ_TICKET, SUMMARY, MUTATE } Target;

typedef struct {
    Target target;
    Action action;
    int id;
} Route;

DeskError route(const Request* req, Route* out);
bool allowed(Role role, Route target);
