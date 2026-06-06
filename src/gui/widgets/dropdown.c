#include "gui/gui_theme.h"
#include "gui/widgets/dropdown.h"

#define DD_ROW_H   34
#define DD_GAP      4

void dropdown_init(Dropdown *d, Rectangle bounds, const char **options, int count, int selected) {
    d->bounds       = bounds;
    d->options      = options;
    d->option_count = count;
    d->selected     = (selected >= 0 && selected < count) ? selected : 0;
    d->is_open      = false;
}

static Rectangle dd_item_rect(const Dropdown *d, int i) {
    return (Rectangle){
        d->bounds.x,
        d->bounds.y + d->bounds.height + DD_GAP + i * DD_ROW_H,
        d->bounds.width,
        DD_ROW_H
    };
}

bool dropdown_update(Dropdown *d) {
    Vector2 m = GetMousePosition();
    bool clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    bool changed = false;

    /* Click on the control box toggles the list. */
    if (clicked && CheckCollisionPointRec(m, d->bounds)) {
        d->is_open = !d->is_open;
        return false;
    }

    if (d->is_open) {
        bool on_list = false;

        for (int i = 0; i < d->option_count; i++) {
            if (CheckCollisionPointRec(m, dd_item_rect(d, i))) {
                on_list = true;
                if (clicked) {
                    if (i != d->selected) {
                        d->selected = i;
                        changed = true;
                    }
                    d->is_open = false;
                }
            }
        }

        /* A click anywhere off the box and list closes the dropdown. */
        if (clicked && !on_list)
            d->is_open = false;
    }

    return changed;
}

static void dd_chevron(Rectangle b, bool up) {
    float x = b.x + b.width - 18;
    float y = b.y + b.height * 0.5f;

    if (up) {
        DrawLineEx((Vector2){ x - 5, y + 2 }, (Vector2){ x, y - 3 }, 2, THEME_TEXT_SECONDARY);
        DrawLineEx((Vector2){ x, y - 3 }, (Vector2){ x + 5, y + 2 }, 2, THEME_TEXT_SECONDARY);
    } else {
        DrawLineEx((Vector2){ x - 5, y - 2 }, (Vector2){ x, y + 3 }, 2, THEME_TEXT_SECONDARY);
        DrawLineEx((Vector2){ x, y + 3 }, (Vector2){ x + 5, y - 2 }, 2, THEME_TEXT_SECONDARY);
    }
}

void dropdown_draw(const Dropdown *d) {
    bool hover = CheckCollisionPointRec(GetMousePosition(), d->bounds);
    Color border = (d->is_open || hover) ? THEME_ACCENT : THEME_BORDER;

    DrawRectangleRounded(d->bounds, 0.25f, 8, THEME_BG_INPUT);
    DrawRectangleRoundedLines(d->bounds, 0.25f, 8, border);

    const char *txt = (d->selected >= 0 && d->selected < d->option_count) ? d->options[d->selected] : "";
    DrawTextEx(g_font_regular, txt,
               (Vector2){ d->bounds.x + 12, d->bounds.y + (d->bounds.height - THEME_FONT_SIZE_MD) * 0.5f },
               THEME_FONT_SIZE_MD, 1, THEME_TEXT_PRIMARY);

    dd_chevron(d->bounds, d->is_open);

    if (hover)
        SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
}

void dropdown_draw_popup(const Dropdown *d) {
    if (!d->is_open)
        return;

    Rectangle list = {
        d->bounds.x,
        d->bounds.y + d->bounds.height + DD_GAP,
        d->bounds.width,
        (float)DD_ROW_H * d->option_count
    };

    DrawRectangleRounded((Rectangle){ list.x + 1, list.y + 3, list.width, list.height }, 0.06f, 8, THEME_SHADOW);
    DrawRectangleRounded(list, 0.06f, 8, THEME_BG_CARD);
    DrawRectangleRoundedLines(list, 0.06f, 8, THEME_BORDER);

    Vector2 m = GetMousePosition();
    for (int i = 0; i < d->option_count; i++) {
        Rectangle r = dd_item_rect(d, i);
        bool hover = CheckCollisionPointRec(m, r);
        bool sel = (i == d->selected);

        if (hover)
            DrawRectangleRounded((Rectangle){ r.x + 4, r.y + 2, r.width - 8, r.height - 4 }, 0.3f, 6, THEME_ACCENT_SOFT);

        Color tc = (hover || sel) ? THEME_ACCENT : THEME_TEXT_PRIMARY;
        Font   tf = sel ? g_font_bold : g_font_regular;
        DrawTextEx(tf, d->options[i],
                   (Vector2){ r.x + 12, r.y + (r.height - THEME_FONT_SIZE_MD) * 0.5f },
                   THEME_FONT_SIZE_MD, 1, tc);
    }
}
