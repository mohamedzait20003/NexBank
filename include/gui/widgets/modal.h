#pragma once
#include <raylib.h>
#include <stdbool.h>

#include "gui/widgets/button.h"

typedef enum { 
    MODAL_NONE = 0,
    MODAL_CONFIRM,
    MODAL_CANCEL
} ModalResult;

typedef struct {
    bool is_open;
    char title[64];
    char message[256];
    Button btn_confirm;
    Button btn_cancel;
} Modal;

ModalResult modal_draw(Modal *m);
void modal_render_top(void);

void modal_close(Modal *m);
void modal_open(Modal *m, const char *title, const char *message, const char *confirm_label, const char *cancel_label);

