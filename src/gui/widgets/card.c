#include "gui/gui_theme.h"
#include "gui/widgets/card.h"

void card_draw(const Card *c) {
    /* Soft, low-opacity drop shadow (two offset layers) for subtle elevation. */
    Rectangle s1 = {c->bounds.x + 1, c->bounds.y + 3, c->bounds.width, c->bounds.height};
    Rectangle s2 = {c->bounds.x + 1, c->bounds.y + 6, c->bounds.width, c->bounds.height};
    DrawRectangleRounded(s2, THEME_CORNER_RADIUS / c->bounds.width, 8, (Color){15, 23, 42, 10});
    DrawRectangleRounded(s1, THEME_CORNER_RADIUS / c->bounds.width, 8, THEME_SHADOW);

    DrawRectangleRounded(c->bounds, THEME_CORNER_RADIUS / c->bounds.width, 8, THEME_BG_CARD);
    DrawRectangleRoundedLines(c->bounds, THEME_CORNER_RADIUS / c->bounds.width, 8, THEME_BORDER);

    /* Accent strip down the left edge — cleaner than a full top bar. */
    DrawRectangle((int)c->bounds.x, (int)c->bounds.y + 8, 4, (int)c->bounds.height - 16, c->accent_color);

    float pad = 16.0f;
    float ty = c->bounds.y + 18;

    if (c->title) {
        DrawTextEx(g_font_regular, c->title, (Vector2){c->bounds.x + pad, ty}, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);
        ty += THEME_FONT_SIZE_SM + 8;
    }

    if (c->value) {
        DrawTextEx(g_font_bold, c->value, (Vector2){c->bounds.x + pad, ty}, THEME_FONT_SIZE_XL, 1, THEME_TEXT_PRIMARY);
        ty += THEME_FONT_SIZE_XL + 8;
    }

    if (c->subtitle) {
        DrawTextEx(g_font_regular, c->subtitle, (Vector2){c->bounds.x + pad, ty}, THEME_FONT_SIZE_SM, 1, c->accent_color);
    }
}
