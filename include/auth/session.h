#pragma once
#include "models/user.h"

void session_cache_init(void);
void session_cache_destroy(void);
void session_cache_purge_expired(void);
void session_cache_remove(const char *token);

int session_cache_put(const Session *s, const User *u);
int session_cache_get(const char *token, User *out_user);