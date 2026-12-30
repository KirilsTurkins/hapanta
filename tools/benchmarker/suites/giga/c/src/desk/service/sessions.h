#pragma once
#include "../security/credentials.h"

DeskError session(Keys keys, int id, const char* credential, char token[512]);
