#pragma once

typedef enum { MEMBER, AGENT } Role;

typedef struct {
    int id, tenant;
    Role role;
} User;
typedef struct {
    User user;
    char proof[65];
} Account;
