#pragma once
#include "../domain/identity.h"
#include "../domain/failure.h"

DeskError load_account(int id, Account* out);
