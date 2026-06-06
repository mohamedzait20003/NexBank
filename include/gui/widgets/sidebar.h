#pragma once
#include <raylib.h>

#define SIDEBAR_LOGOUT (-2)
#define SIDEBAR_MAX_ITEMS 16


typedef struct {
    const char *label;
    const char *icon_path;
} SidebarItem;

typedef struct {
    SidebarItem items[SIDEBAR_MAX_ITEMS];
    int item_count;
    int selected_index;
    Rectangle bounds;
    const char *header_title;
} Sidebar;

int sidebar_draw(Sidebar *s);

void sidebar_add_item(Sidebar *s, const char *label, const char *icon_path);
void sidebar_init(Sidebar *s, float x, float y, float w, float h, const char *header_title);