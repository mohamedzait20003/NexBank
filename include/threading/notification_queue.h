#pragma once
#include <stdint.h>

typedef struct {
    uint32_t user_id;
    char type[64];
    char title[256];
    char body[512];
} Notification;

void notif_queue_init(void);
void notif_queue_destroy(void);

int notif_queue_count(void);
int notif_queue_push(const Notification *n);
int notif_queue_pop(Notification *out, int timeout_ms);
