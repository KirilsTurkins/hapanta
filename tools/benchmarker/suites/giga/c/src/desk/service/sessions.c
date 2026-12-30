#include "sessions.h"
#include "../repository/accounts.h"
#include "../security/tokens.h"

DeskError session(Keys keys, int id, const char* credential, char token[512]) {
    Account account;
    DeskError err = load_account(id, &account);
    if (err == D_OK)
        err = check_key(keys.login, credential, account.proof);
    return err == D_OK ? issue(keys, account.user, token) : err;
}
