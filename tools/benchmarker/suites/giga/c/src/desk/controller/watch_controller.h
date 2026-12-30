#pragma once
#include "request.h"
#include "response.h"
#include "../security/credentials.h"
#include "../service/subscriptions.h"

Response handle_watch(Subscriptions* watches, Keys keys, const Request* req);
