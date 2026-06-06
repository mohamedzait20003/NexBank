#include <string.h>

#include "gui/gui_theme.h"
#include "gui/widgets/sidebar.h"

#define ITEM_HEIGHT 50

void sidebar_init(Sidebar *s, float x, float y, float w, float h, const char *header_title) {
    memset(s, 0, sizeof(*s));
    s->bounds = (Rectangle){x, y, w, h};
    s->header_title  = header_title;
    s->selected_index = 0;
}

void sidebar_add_item(Sidebar *s, const char *label, const char *icon_path) {
    if (s->item_count >= SIDEBAR_MAX_ITEMS)
        return;

    s->items[s->item_count].label = label;
    s->items[s->item_count].icon_path = icon_path;
    s->item_count++;
}

int sidebar_draw(Sidebar *s) {
    int clicked = -1;
    Vector2 mouse = GetMousePosition();
    bool released = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);

    DrawRectangle((int)s->bounds.x, (int)s->bounds.y, (int)s->bounds.width, (int)s->bounds.height, THEME_BG_SIDEBAR);
    DrawLine((int)(s->bounds.x + s->bounds.width), (int)s->bounds.y, (int)(s->bounds.x + s->bounds.width), (int)(s->bounds.y + s->bounds.height), THEME_BORDER);

    /* Brand header */
    DrawLine((int)s->bounds.x, (int)(s->bounds.y + 70), (int)(s->bounds.x + s->bounds.width), (int)(s->bounds.y + 70), THEME_BORDER);

    if (s->header_title) {
        DrawTextEx(g_font_bold, s->header_title, (Vector2){s->bounds.x + 20, s->bounds.y + 24}, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    }

    float y = s->bounds.y + 84;

    for (int i = 0; i < s->item_count; i++) {
        Rectangle item_rect = {s->bounds.x + 10, y, s->bounds.width - 20, ITEM_HEIGHT - 6};

        bool is_selected = (i == s->selected_index);
        bool is_hovered = CheckCollisionPointRec(mouse, item_rect);

        if (is_selected)
            DrawRectangleRounded(item_rect, 0.25f, 8, THEME_ACCENT_SOFT);
        else if (is_hovered)
            DrawRectangleRounded(item_rect, 0.25f, 8, THEME_BG_SECONDARY);

        if (is_selected)
            DrawRectangle((int)s->bounds.x + 10, (int)y + 6, 3, ITEM_HEIGHT - 18, THEME_ACCENT);

        Color tc = is_selected ? THEME_ACCENT : THEME_TEXT_SECONDARY;
        Font   tf = is_selected ? g_font_bold : g_font_regular;
        DrawTextEx(tf, s->items[i].label, (Vector2){s->bounds.x + 28, y + (ITEM_HEIGHT - 6 - THEME_FONT_SIZE_MD)*0.5f}, THEME_FONT_SIZE_MD, 1, tc);

        if (is_hovered && released) {
            s->selected_index = i;
            clicked = i;
        }

        y += ITEM_HEIGHT;
    }

    /* Pinned Logout row, anchored to the bottom and separated by a divider. */
    float ly = s->bounds.y + s->bounds.height - 58;
    DrawLine((int)s->bounds.x + 16, (int)ly - 12, (int)(s->bounds.x + s->bounds.width - 16), (int)ly - 12, THEME_BORDER);

    Rectangle logout_rect = {s->bounds.x + 10, ly, s->bounds.width - 20, ITEM_HEIGHT - 6};
    bool logout_hover = CheckCollisionPointRec(mouse, logout_rect);

    if (logout_hover)
        DrawRectangleRounded(logout_rect, 0.25f, 8, (Color){254, 242, 242, 255});

    DrawTextEx(g_font_bold, "Log Out", (Vector2){s->bounds.x + 28, ly + (ITEM_HEIGHT - 6 - THEME_FONT_SIZE_MD)*0.5f}, THEME_FONT_SIZE_MD, 1, THEME_ERROR);

    if (logout_hover && released)
        clicked = SIDEBAR_LOGOUT;

    return clicked;
}
