#pragma once
#include <raylib.h>
#include <stdbool.h>

typedef struct {
    Rectangle bounds;
    const char *label;
    Color bg_color;
    Color text_color;
    Color hover_color;
    bool is_disabled;
    float corner_radius;
    int font_size;
} Button;


bool button_draw(const Button *btn);

Button button_make_back(float screen_w);
Button button_make(float x, float y, float w, float h, const char *label);
Button button_make_primary(float x, float y, float w, float h, const char *label);
Button button_make_danger(float x, float y, float w, float h, const char *label);