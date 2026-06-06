#pragma once
#include <raylib.h>

typedef struct {
    Rectangle bounds;
    const char *title;
    const char *value;
    const char *subtitle;
    Color accent_color;
} Card;

void card_draw(const Card *c);
