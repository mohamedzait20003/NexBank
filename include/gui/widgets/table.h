#pragma once
#include <raylib.h>

#define TABLE_MAX_COLS  10
#define TABLE_MAX_ROWS 200

typedef struct {
    Rectangle   bounds;
    const char *col_headers[TABLE_MAX_COLS];
    float col_widths[TABLE_MAX_COLS];
    int col_count;
    char rows[TABLE_MAX_ROWS][TABLE_MAX_COLS][128];
    int row_count;
    int scroll_offset;
    int selected_row;
    int rows_visible;
} Table;


void table_update(Table *t);
void table_draw(const Table *t);
void table_clear_rows(Table *t);
void table_set_bounds(Table *t, Rectangle bounds);
void table_set_row(Table *t, int row, const char **cells);
void table_init(Table *t, Rectangle bounds, const char **headers, const float *widths, int col_count);


int table_get_selected(const Table *t);
