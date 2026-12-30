#pragma once
#include "request.h"
#include "response.h"
#include "../security/credentials.h"

Response handle_ticket(Keys keys, const Request* req);
