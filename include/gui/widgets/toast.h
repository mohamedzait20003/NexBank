#pragma once
#include <raylib.h>

#define TOAST_QUEUE_MAX 4

typedef enum { 
    TOAST_INFO = 0,
    TOAST_SUCCESS,
    TOAST_WARNING,
    TOAST_ERROR
} ToastType;

typedef struct {
    char message[256];
    ToastType type;
    float ttl;
    float slide_x; 
} Toast;

typedef struct {
    Toast queue[TOAST_QUEUE_MAX];
    int   count;
} ToastManager;

void toast_manager_init(ToastManager *tm);
void toast_manager_draw(const ToastManager *tm);
void toast_manager_update(ToastManager *tm, float dt);
void toast_push(ToastManager *tm, const char *msg, ToastType type, float duration);

/* Convenience wrappers */
void toast_info(const char *msg);
void toast_error(const char *msg);
void toast_success(const char *msg);
void toast_warning(const char *msg);

extern ToastManager g_toasts;
