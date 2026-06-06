#pragma once
#include <raylib.h>
#include <stdbool.h>

#define TEXT_INPUT_MAX 255

typedef struct {
    Rectangle bounds;
    char buffer[TEXT_INPUT_MAX + 1];
    int len;
    int cursor_pos;
    bool is_focused;
    bool is_password;
    const char *placeholder;
    const char *error_msg;
    float cursor_blink_timer;
} TextInput;

bool text_input_check_click(TextInput *ti);

void text_input_focus(TextInput *ti);
void text_input_clear(TextInput *ti);
void text_input_update(TextInput *ti);
void text_input_draw(const TextInput *ti);
void text_input_set(TextInput *ti, const char *value);
void text_input_init(TextInput *ti, float x, float y, float w, float h, const char *placeholder, bool is_password);
