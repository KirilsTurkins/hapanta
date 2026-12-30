#pragma once
#include <stdbool.h>
#include <string.h>

typedef enum { CREATE_TICKET, CLAIM, RESOLVE, REOPEN } Action;

typedef struct {
    Action action;
    int id, op, revision, priority;
    char title[61];
} Command;

static inline bool valid_creation(const Command* cmd) {
    const char* alphabet = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-";
    return cmd->priority >= 1 && cmd->priority <= 5 && *cmd->title &&
           strspn(cmd->title, alphabet) == strlen(cmd->title);
}
