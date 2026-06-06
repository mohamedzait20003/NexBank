#pragma once
#include "models/user.h"

#define AUTH_MAX_FAILED_LOGINS  5
#define AUTH_LOCKOUT_MINUTES   15
#define SESSION_TTL_MINUTES    30

int auth_register(const char *username, const char *email, const char *password, const char *full_name, const char *phone, AuthResult *out);
int auth_login(const char *username, const char *password, const char *ip_address, AuthResult *out);

int auth_logout(const char *token);
int auth_validate_session(const char *token, User *out_user);
