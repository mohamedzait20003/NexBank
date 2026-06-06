#include <stdio.h>
#include <string.h>

#include "gui/gui_theme.h"
#include "gui/widgets/table.h"


#define ROW_HEIGHT 36
#define HEADER_HEIGHT 40


void table_init(Table *t, Rectangle bounds, const char **headers, const float *widths, int col_count) {
    memset(t, 0, sizeof(*t));
    t->bounds    = bounds;
    t->col_count = col_count < TABLE_MAX_COLS ? col_count : TABLE_MAX_COLS;

    t->selected_row = -1;
    t->rows_visible = (int)((bounds.height - HEADER_HEIGHT) / ROW_HEIGHT);

    for (int i = 0; i < t->col_count; i++) {
        t->col_headers[i] = headers[i];
        t->col_widths[i] = widths[i];
    }
}

void table_set_bounds(Table *t, Rectangle bounds) {
    t->bounds = bounds;
    t->rows_visible = (int)((bounds.height - HEADER_HEIGHT) / ROW_HEIGHT);

    if (t->rows_visible < 1)
        t->rows_visible = 1;

    int max_off = t->row_count - t->rows_visible;
    if (max_off < 0)
        max_off = 0;
    if (t->scroll_offset > max_off)
        t->scroll_offset = max_off;
}

void table_set_row(Table *t, int row, const char **cells) {
    if (row < 0 || row >= TABLE_MAX_ROWS)
        return;

    for (int c = 0; c < t->col_count; c++) {
        strncpy(t->rows[row][c], cells[c] ? cells[c] : "", 127);
    }

    if (row >= t->row_count)
        t->row_count = row + 1;
}

void table_clear_rows(Table *t) {
    t->row_count = 0;
    t->selected_row = -1;
    t->scroll_offset = 0;
}

void table_update(Table *t) {
    float wheel = GetMouseWheelMove();
    
    if (wheel != 0 && CheckCollisionPointRec(GetMousePosition(), t->bounds)) {
        t->scroll_offset -= (int)wheel;
        if (t->scroll_offset < 0)
            t->scroll_offset = 0;

        int max_off = t->row_count - t->rows_visible;

        if (t->scroll_offset > max_off && max_off > 0)
            t->scroll_offset = max_off;
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        Vector2 mouse = GetMousePosition();
        float y = t->bounds.y + HEADER_HEIGHT;

        for (int i = 0; i < t->rows_visible; i++) {
            int row_idx = i + t->scroll_offset;

            if (row_idx >= t->row_count)
                break;

            Rectangle row_rect = {t->bounds.x, y, t->bounds.width, ROW_HEIGHT};
            if (CheckCollisionPointRec(mouse, row_rect)) {
                t->selected_row = row_idx;
                break;
            }

            y += ROW_HEIGHT;
        }
    }
}

void table_draw(const Table *t) {
    DrawRectangle((int)t->bounds.x, (int)t->bounds.y, (int)t->bounds.width, HEADER_HEIGHT, THEME_BG_SECONDARY);
    DrawRectangleLines((int)t->bounds.x, (int)t->bounds.y, (int)t->bounds.width, HEADER_HEIGHT, THEME_BORDER);

    float x = t->bounds.x;
    for (int c = 0; c < t->col_count; c++) {
        float cw = t->bounds.width * t->col_widths[c];
        DrawTextEx(g_font_bold, t->col_headers[c], (Vector2){x + 8, t->bounds.y + (HEADER_HEIGHT - THEME_FONT_SIZE_SM)*0.5f}, THEME_FONT_SIZE_SM, 1, THEME_ACCENT);
        x += cw;
    }

    float y = t->bounds.y + HEADER_HEIGHT;
    for (int i = 0; i < t->rows_visible; i++) {
        int row_idx = i + t->scroll_offset;

        if (row_idx >= t->row_count)
            break;

        bool is_selected = (row_idx == t->selected_row);
        bool is_hovered  = CheckCollisionPointRec(GetMousePosition(), (Rectangle){t->bounds.x, y, t->bounds.width, ROW_HEIGHT});
        
        Color row_bg = is_selected ? THEME_ACCENT_SOFT : is_hovered  ? THEME_BG_SECONDARY : (i % 2 == 0 ? THEME_BG_CARD : (Color){250, 251, 253, 255});

        DrawRectangle((int)t->bounds.x, (int)y, (int)t->bounds.width, ROW_HEIGHT, row_bg);
        DrawLine((int)t->bounds.x, (int)(y + ROW_HEIGHT), (int)(t->bounds.x + t->bounds.width), (int)(y + ROW_HEIGHT), THEME_BORDER);

        if (is_selected)
            DrawRectangle((int)t->bounds.x, (int)y, 3, ROW_HEIGHT, THEME_ACCENT);

        float cx = t->bounds.x;
        Color tc = is_selected ? THEME_ACCENT : THEME_TEXT_PRIMARY;
        
        for (int c = 0; c < t->col_count; c++) {
            float cw = t->bounds.width * t->col_widths[c];
            
            BeginScissorMode((int)cx, (int)y, (int)cw - 4, ROW_HEIGHT);
            DrawTextEx(g_font_regular, t->rows[row_idx][c], (Vector2){cx + 8, y + (ROW_HEIGHT - THEME_FONT_SIZE_SM)*0.5f}, THEME_FONT_SIZE_SM, 1, tc);
            
            EndScissorMode();
            cx += cw;
        }

        y += ROW_HEIGHT;
    }

    DrawRectangleLines((int)t->bounds.x, (int)t->bounds.y, (int)t->bounds.width, (int)t->bounds.height, THEME_BORDER);
}

int table_get_selected(const Table *t) {
    return t->selected_row;
}
