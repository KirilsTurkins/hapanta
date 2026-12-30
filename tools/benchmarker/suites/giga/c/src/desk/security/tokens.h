#pragma once
#include "credentials.h"
#include "../domain/identity.h"

DeskError issue(Keys keys, User user, char token[512]);
DeskError verify(Keys keys, const char* header, User* user);
