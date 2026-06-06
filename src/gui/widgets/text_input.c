#include <stdio.h>
#include <string.h>

#include "gui/gui_theme.h"
#include "gui/widgets/text_input.h"

static bool s_focus_next = false;

void text_input_init(TextInput *ti, float x, float y, float w, float h, const char *placeholder, bool is_password) {
    memset(ti, 0, sizeof(*ti));
    ti->bounds = (Rectangle){x, y, w, h};

    ti->placeholder = placeholder;
    ti->is_password = is_password;
}

bool text_input_check_click(TextInput *ti) {
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        ti->is_focused = CheckCollisionPointRec(GetMousePosition(), ti->bounds);
    }

    return ti->is_focused;
}

void text_input_update(TextInput *ti) {
    if (s_focus_next) {
        ti->is_focused = true;
        ti->cursor_blink_timer = 0.0f;
        s_focus_next = false;
    }

    text_input_check_click(ti);
    ti->cursor_blink_timer += GetFrameTime();

    if (!ti->is_focused)
        return;

    if (IsKeyPressed(KEY_TAB)) {
        ti->is_focused = false;
        s_focus_next = true;
        return;
    }

    if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && ti->len > 0) {
        ti->buffer[--ti->len] = '\0';
        ti->cursor_pos = ti->len;
    }

    int ch;
    while ((ch = GetCharPressed()) > 0) {
        if (ti->len < TEXT_INPUT_MAX && ch >= 32 && ch < 127) {
            ti->buffer[ti->len++] = (char)ch;
            ti->buffer[ti->len] = '\0';
            ti->cursor_pos = ti->len;
        }
    }
}

void text_input_focus(TextInput *ti) {
    ti->is_focused = true;
    ti->cursor_blink_timer = 0.0f;
}

void text_input_draw(const TextInput *ti) {
    bool focused = ti->is_focused;
    Color border = focused ? THEME_ACCENT : THEME_BORDER;
    Color bg = THEME_BG_INPUT;

    DrawRectangleRounded(ti->bounds, THEME_CORNER_RADIUS / ti->bounds.width, 8, bg);
    DrawRectangleRoundedLines(ti->bounds, THEME_CORNER_RADIUS / ti->bounds.width, 8, border);

    float pad = 12.0f;
    float text_x = ti->bounds.x + pad;
    float text_y = ti->bounds.y + (ti->bounds.height - THEME_FONT_SIZE_MD) * 0.5f;

    if (ti->len == 0 && ti->placeholder) {
        DrawTextEx(g_font_regular, ti->placeholder, (Vector2){text_x, text_y}, THEME_FONT_SIZE_MD, 1, THEME_TEXT_MUTED);
    } else {
        char display[TEXT_INPUT_MAX + 1];

        if (ti->is_password) {
            for (int i = 0; i < ti->len; i++)
                display[i] = '*';
            
            display[ti->len] = '\0';
        } else {
            memcpy(display, ti->buffer, ti->len + 1);
        }

        BeginScissorMode((int)ti->bounds.x, (int)ti->bounds.y, (int)ti->bounds.width, (int)ti->bounds.height);
        DrawTextEx(g_font_regular, display, (Vector2){text_x, text_y}, THEME_FONT_SIZE_MD, 1, THEME_TEXT_PRIMARY);
        EndScissorMode();
    }

    if (focused && (int)(ti->cursor_blink_timer * 2) % 2 == 0) {
        char sub[TEXT_INPUT_MAX + 1];
        
        if (ti->is_password) {
            for (int i = 0; i < ti->len; i++)
                sub[i] = '*';
            
            sub[ti->len] = '\0';
        } else {
            memcpy(sub, ti->buffer, ti->len + 1);
        }

        Vector2 sz = MeasureTextEx(g_font_regular, sub, THEME_FONT_SIZE_MD, 1);
        
        float cx = text_x + sz.x + 2;
        DrawRectangle((int)cx, (int)text_y, 2, THEME_FONT_SIZE_MD, THEME_ACCENT);
    }

    if (ti->error_msg) {
        DrawTextEx(g_font_regular, ti->error_msg, (Vector2){ti->bounds.x, ti->bounds.y + ti->bounds.height + 4}, THEME_FONT_SIZE_SM, 1, THEME_ERROR);
    }
}

void text_input_clear(TextInput *ti) {
    memset(ti->buffer, 0, sizeof(ti->buffer));
    ti->len = ti->cursor_pos = 0;
}

void text_input_set(TextInput *ti, const char *value) {
    if (!value) { 
        text_input_clear(ti);
        return; 
    }
    
    strncpy(ti->buffer, value, TEXT_INPUT_MAX);
    ti->len = (int)strlen(ti->buffer);
    ti->cursor_pos = ti->len;
}
