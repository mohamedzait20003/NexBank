#pragma once
#include <raylib.h>
#include <stdbool.h>

/* A simple select / combobox: a closed control showing the current value, and
   a pop-up option list when opened.

   Because the open list must paint on top of everything else, drawing is split:
     - dropdown_update()      : hit-testing only, call in the update phase
     - dropdown_draw()        : the closed control, call where it sits
     - dropdown_draw_popup()  : the open list, call LAST (after other widgets) */
typedef struct {
    Rectangle    bounds;
    const char **options;
    int          option_count;
    int          selected;
    bool         is_open;
} Dropdown;

void dropdown_init(Dropdown *d, Rectangle bounds, const char **options, int count, int selected);

bool dropdown_update(Dropdown *d);          /* returns true if the selection changed */
void dropdown_draw(const Dropdown *d);
void dropdown_draw_popup(const Dropdown *d);
