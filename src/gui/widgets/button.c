#include <string.h>

#include "gui/gui_theme.h"
#include "gui/widgets/button.h"


/* Secondary / neutral button: white surface, indigo label, soft tint on hover. */
Button button_make(float x, float y, float w, float h, const char *label) {
    Button b = {0};

    b.bounds = (Rectangle){x, y, w, h};
    b.label = label;

    b.bg_color = THEME_BG_CARD;
    b.text_color = THEME_ACCENT;

    b.hover_color = THEME_ACCENT_SOFT;
    b.corner_radius = THEME_CORNER_RADIUS;
    b.font_size = THEME_FONT_SIZE_MD;
    return b;
}

/* Primary call-to-action: filled indigo, white label. */
Button button_make_primary(float x, float y, float w, float h, const char *label) {
    Button b = button_make(x, y, w, h, label);
    b.bg_color = THEME_ACCENT;
    b.text_color  = THEME_TEXT_ON_ACCENT;
    b.hover_color = THEME_ACCENT_DIM;
    return b;
}

/* Destructive action: filled red, white label. */
Button button_make_danger(float x, float y, float w, float h, const char *label) {
    Button b = button_make(x, y, w, h, label);
    b.bg_color = THEME_ERROR;
    b.text_color = THEME_TEXT_ON_ACCENT;
    b.hover_color = (Color){185, 28, 28, 255};
    return b;
}

/* Standard "Back" button: compact secondary button pinned to the top-right
 * of the content area, consistent across every screen. */
Button button_make_back(float screen_w) {
    Button b = button_make(screen_w - 124.0f, 22.0f, 100.0f, 36.0f, "< Back");
    b.font_size = THEME_FONT_SIZE_SM;
    return b;
}

bool button_draw(const Button *btn) {
    if (!btn)
        return false;

    Vector2 mouse = GetMousePosition();
    bool is_over = CheckCollisionPointRec(mouse, btn->bounds);
    bool clicked = is_over && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && !btn->is_disabled;

    Color bg = btn->is_disabled ? (Color){btn->bg_color.r/2, btn->bg_color.g/2, btn->bg_color.b/2, 200} : (is_over ? btn->hover_color : btn->bg_color);

    Rectangle draw_rect = btn->bounds;
    if (is_over && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !btn->is_disabled) {
        float shrink = 2.0f;

        draw_rect.x += shrink;
        draw_rect.y += shrink;

        draw_rect.width -= shrink*2;
        draw_rect.height -= shrink*2;
    }

    DrawRectangleRounded(draw_rect, btn->corner_radius / draw_rect.width, 8, bg);
    DrawRectangleRoundedLines(draw_rect, btn->corner_radius / draw_rect.width, 8, THEME_BORDER);

    Vector2 text_size = MeasureTextEx(g_font_bold, btn->label, (float)btn->font_size, 1);
    Vector2 text_pos  = {
        draw_rect.x + (draw_rect.width  - text_size.x) * 0.5f,
        draw_rect.y + (draw_rect.height - text_size.y) * 0.5f
    };

    Color tc = btn->is_disabled ? THEME_TEXT_MUTED : btn->text_color;
    DrawTextEx(g_font_bold, btn->label, text_pos, (float)btn->font_size, 1, tc);

    if (is_over && !btn->is_disabled)
        SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);

    return clicked;
}
