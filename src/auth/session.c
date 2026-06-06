#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "auth/auth.h"
#include "auth/session.h"
#include "utils/logger.h"
#include "utils/error_codes.h"


#define SESSION_BUCKETS 64

typedef struct SessionEntry {
    Session session;
    User user;
    time_t cached_at;
    struct SessionEntry *next;
} SessionEntry;

static SessionEntry *g_buckets[SESSION_BUCKETS];
static CRITICAL_SECTION g_cs;
static int g_ready = 0;

static unsigned int hash_token(const char *token) {
    unsigned int h = 5381;
    while (*token) {
        h = h * 33 + (unsigned char)*token++;
    }

    return h % SESSION_BUCKETS;
}

void session_cache_init(void) {
    memset(g_buckets, 0, sizeof(g_buckets));
    InitializeCriticalSection(&g_cs);
    g_ready = 1;
}

void session_cache_destroy(void) {
    if (!g_ready) 
        return;

    EnterCriticalSection(&g_cs);

    for (int i = 0; i < SESSION_BUCKETS; i++) {
        SessionEntry *e = g_buckets[i];

        while (e) { 
            SessionEntry *next = e->next;
            free(e);
            e = next;
        }

        g_buckets[i] = NULL;
    }

    LeaveCriticalSection(&g_cs);
    DeleteCriticalSection(&g_cs);
    g_ready = 0;
}

int session_cache_put(const Session *s, const User *u) {
    if (!g_ready) 
        return BANK_ERR_THREAD;

    unsigned int idx = hash_token(s->token);

    EnterCriticalSection(&g_cs);
    SessionEntry *e = g_buckets[idx];

    while (e) {
        if (strcmp(e->session.token, s->token) == 0) {
            e->session = *s;
            e->user = *u;
            e->cached_at = time(NULL);
            LeaveCriticalSection(&g_cs);
            return BANK_OK;
        }

        e = e->next;
    }

    SessionEntry *ne = (SessionEntry *)malloc(sizeof(SessionEntry));

    if (!ne) { 
        LeaveCriticalSection(&g_cs);
        return BANK_ERR_DB;
    }

    ne->session = *s;
    ne->user = *u;

    ne->cached_at = time(NULL);
    ne->next = g_buckets[idx];

    g_buckets[idx] = ne;
    LeaveCriticalSection(&g_cs);
    return BANK_OK;
}

int session_cache_get(const char *token, User *out_user) {
    if (!g_ready) 
        return BANK_ERR_NOT_FOUND;

    unsigned int idx = hash_token(token);
    time_t now = time(NULL);

    EnterCriticalSection(&g_cs);
    SessionEntry *e = g_buckets[idx];

    while (e) {
        if (strcmp(e->session.token, token) == 0) {
            if (now - e->cached_at > SESSION_TTL_MINUTES * 60) {
                LeaveCriticalSection(&g_cs);
                return BANK_ERR_NOT_FOUND;
            }

            if (out_user) 
                *out_user = e->user;

            LeaveCriticalSection(&g_cs);
            return BANK_OK;
        }

        e = e->next;
    }
    
    LeaveCriticalSection(&g_cs);
    return BANK_ERR_NOT_FOUND;
}

void session_cache_remove(const char *token) {
    if (!g_ready) 
        return;

    unsigned int idx = hash_token(token);
    EnterCriticalSection(&g_cs);
    SessionEntry **pp = &g_buckets[idx];

    while (*pp) {
        if (strcmp((*pp)->session.token, token) == 0) {
            SessionEntry *del = *pp;
            *pp = del->next;
            free(del);
            break;
        }

        pp = &(*pp)->next;
    }

    LeaveCriticalSection(&g_cs);
}

void session_cache_purge_expired(void) {
    if (!g_ready) 
        return;

    time_t now = time(NULL);
    EnterCriticalSection(&g_cs);

    for (int i = 0; i < SESSION_BUCKETS; i++) {
        SessionEntry **pp = &g_buckets[i];

        while (*pp) {
            if (now - (*pp)->cached_at > SESSION_TTL_MINUTES * 60) {
                SessionEntry *del = *pp;
                *pp = del->next;
                free(del);
            } else {
                pp = &(*pp)->next;
            }
        }
    }
    
    LeaveCriticalSection(&g_cs);
}
