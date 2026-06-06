#include <stdio.h>
#include <string.h>

#include "gui/gui_theme.h"
#include "gui/widgets/modal.h"

#define MODAL_W 480.0f
#define MODAL_H 220.0f

static Modal *g_pending_modal = NULL;

static void modal_draw_message(const char *msg, float x, float y, float max_w) {
    char line[600] = "";
    char test[760];

    const char *p = msg;
    float line_h = THEME_FONT_SIZE_MD + 6.0f;

    while (*p) {
        while (*p == ' ')
            p++;

        char word[256];
        int wi = 0;
        while (*p && *p != ' ' && wi < (int)sizeof(word) - 1)
            word[wi++] = *p++;

        word[wi] = '\0';

        if (wi == 0)
            break;

        if (line[0] == '\0')
            snprintf(test, sizeof(test), "%s", word);
        else
            snprintf(test, sizeof(test), "%s %s", line, word);

        if (MeasureTextEx(g_font_regular, test, THEME_FONT_SIZE_MD, 1).x <= max_w) {
            snprintf(line, sizeof(line), "%s", test);
        } else {
            DrawTextEx(g_font_regular, line, (Vector2){ x, y }, THEME_FONT_SIZE_MD, 1, THEME_TEXT_SECONDARY);
            y += line_h;
            snprintf(line, sizeof(line), "%s", word);
        }
    }

    if (line[0] != '\0')
        DrawTextEx(g_font_regular, line, (Vector2){ x, y }, THEME_FONT_SIZE_MD, 1, THEME_TEXT_SECONDARY);
}

void modal_open(Modal *m, const char *title, const char *message, const char *confirm_label, const char *cancel_label) {
    m->is_open = true;

    snprintf(m->title, sizeof(m->title), "%s", title ? title : "");
    snprintf(m->message, sizeof(m->message), "%s", message ? message : "");

    float cx = (GetScreenWidth() - MODAL_W) * 0.5f;
    float cy = (GetScreenHeight() - MODAL_H) * 0.5f;

    m->btn_confirm = button_make_primary(cx + MODAL_W - 220, cy + MODAL_H - 56, 100, 40, confirm_label ? confirm_label : "OK");
    m->btn_cancel = button_make(cx + MODAL_W - 110, cy + MODAL_H - 56, 90, 40, cancel_label ? cancel_label : "Cancel");
}

void modal_close(Modal *m) {
    m->is_open = false;
}

ModalResult modal_draw(Modal *m) {
    if (!m->is_open)
        return MODAL_NONE;

    float cx = (GetScreenWidth() - MODAL_W) * 0.5f;
    float cy = (GetScreenHeight() - MODAL_H) * 0.5f;

    m->btn_confirm.bounds.x = cx + MODAL_W - 220;
    m->btn_confirm.bounds.y = cy + MODAL_H - 56;
    m->btn_cancel.bounds.x = cx + MODAL_W - 110;
    m->btn_cancel.bounds.y = cy + MODAL_H - 56;

    g_pending_modal = m;

    Vector2 mouse = GetMousePosition();
    bool released = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);

    if (released && CheckCollisionPointRec(mouse, m->btn_confirm.bounds)) {
        m->is_open = false;
        g_pending_modal = NULL;
        return MODAL_CONFIRM;
    }

    if (released && CheckCollisionPointRec(mouse, m->btn_cancel.bounds)) {
        m->is_open = false;
        g_pending_modal = NULL;
        return MODAL_CANCEL;
    }

    return MODAL_NONE;
}

void modal_render_top(void) {
    Modal *m = g_pending_modal;
    g_pending_modal = NULL;

    if (!m || !m->is_open)
        return;

    float cx = (GetScreenWidth() - MODAL_W) * 0.5f;
    float cy = (GetScreenHeight() - MODAL_H) * 0.5f;

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), (Color){15, 23, 42, 120});
    DrawRectangleRounded((Rectangle){cx, cy + 6, MODAL_W, MODAL_H}, 0.06f, 8, (Color){15, 23, 42, 40});

    Rectangle box = {cx, cy, MODAL_W, MODAL_H};
    DrawRectangleRounded(box, 0.06f, 8, THEME_BG_CARD);
    DrawRectangleRoundedLines(box, 0.06f, 8, THEME_BORDER);

    DrawTextEx(g_font_bold, m->title, (Vector2){cx + 20, cy + 18}, THEME_FONT_SIZE_LG, 1, THEME_TEXT_PRIMARY);
    DrawLine((int)cx + 20, (int)(cy + 52), (int)(cx + MODAL_W - 20), (int)(cy + 52), THEME_BORDER);

    modal_draw_message(m->message, cx + 20, cy + 72, MODAL_W - 40);

    button_draw(&m->btn_confirm);
    button_draw(&m->btn_cancel);
}
