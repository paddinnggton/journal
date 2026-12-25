#ifndef ROUTES_H
#define ROUTES_H

#include "http.h"

void routes_handle(socket_t client, const HttpRequest *req, const char *public_dir);

#endif
