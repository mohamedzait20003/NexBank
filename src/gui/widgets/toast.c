#include <stdio.h>
#include <string.h>

#include "gui/gui_theme.h"
#include "gui/widgets/toast.h"


#define TOAST_W 340.0f
#define TOAST_H 52.0f

#define TOAST_MARGIN 12.0f
#define TOAST_SLIDE_SPEED 800.0f

static Color toast_colors[] = {
    {14,  165, 233, 255},
    {22,  163, 74,  255},
    {217, 119, 6,   255},
    {220, 38,  38,  255},
};

static const char *toast_icons[] = {
    "i",
    "✓",
    "!",
    "✗"
};

void toast_manager_init(ToastManager *tm) {
    memset(tm, 0, sizeof(*tm));
}

void toast_push(ToastManager *tm, const char *msg, ToastType type, float duration) {
    if (!tm || tm->count >= TOAST_QUEUE_MAX)
        return;
    
    Toast *t = &tm->queue[tm->count++];
    strncpy(t->message, msg, 255);

    t->type = type;
    t->ttl = duration > 0 ? duration : 3.0f;

    t->slide_x = TOAST_W;
}

void toast_manager_update(ToastManager *tm, float dt) {
    for (int i = 0; i < tm->count; ) {
        Toast *t = &tm->queue[i];
        t->ttl -= dt;

        if (t->slide_x > 0)
            t->slide_x -= TOAST_SLIDE_SPEED * dt;

        if (t->slide_x < 0)
            t->slide_x = 0;

        if (t->ttl <= 0) {
            t->slide_x += TOAST_SLIDE_SPEED * dt * 1.5f;

            if (t->slide_x > TOAST_W) {
                for (int j = i; j < tm->count - 1; j++)
                    tm->queue[j] = tm->queue[j+1];

                tm->count--;
                continue;
            }
        }
        i++;
    }
}

void toast_manager_draw(const ToastManager *tm) {
    for (int i = 0; i < tm->count; i++) {
        const Toast *t = &tm->queue[i];

        float x = GetScreenWidth() - TOAST_W - TOAST_MARGIN + t->slide_x;
        float y = TOAST_MARGIN + i * (TOAST_H + TOAST_MARGIN);
        
        Color bg = THEME_BG_CARD;
        Color accent = toast_colors[t->type];

        DrawRectangleRounded((Rectangle){x + 1, y + 3, TOAST_W, TOAST_H}, 0.15f, 8, THEME_SHADOW);
        DrawRectangleRounded((Rectangle){x, y, TOAST_W, TOAST_H}, 0.15f, 8, bg);
        DrawRectangleRoundedLines((Rectangle){x, y, TOAST_W, TOAST_H}, 0.15f, 8, THEME_BORDER);

        DrawRectangle((int)x, (int)y, 5, (int)TOAST_H, accent);

        DrawTextEx(g_font_bold, toast_icons[t->type], (Vector2){x + 14, y + (TOAST_H - THEME_FONT_SIZE_MD)*0.5f}, THEME_FONT_SIZE_MD, 1, accent);
        DrawTextEx(g_font_regular, t->message, (Vector2){x + 32, y + (TOAST_H - THEME_FONT_SIZE_SM)*0.5f}, THEME_FONT_SIZE_SM, 1, THEME_TEXT_PRIMARY);
    }
}

void toast_info(const char *msg) {
    toast_push(&g_toasts, msg, TOAST_INFO, 3.0f);
}

void toast_success(const char *msg) {
    toast_push(&g_toasts, msg, TOAST_SUCCESS, 3.0f);
}

void toast_warning(const char *msg) {
    toast_push(&g_toasts, msg, TOAST_WARNING, 4.0f);
}

void toast_error(const char *msg) {
    toast_push(&g_toasts, msg, TOAST_ERROR, 5.0f);
}
