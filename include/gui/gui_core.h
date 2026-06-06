#pragma once

#include <raylib.h>

typedef enum {
    SCREEN_SPLASH = 0,
    SCREEN_LOGIN,
    SCREEN_REGISTER,
    SCREEN_USER_DASHBOARD,
    SCREEN_DEPOSIT,
    SCREEN_WITHDRAW,
    SCREEN_PAYMENTS,
    SCREEN_TRANSACTIONS,
    SCREEN_LOANS,
    SCREEN_INVESTMENTS,
    SCREEN_SUPPORT,
    SCREEN_CURRENCY,
    SCREEN_ADMIN_DASHBOARD,
    SCREEN_ADMIN_LOANS,
    SCREEN_ADMIN_SUPPORT,
    SCREEN_ADMIN_REPORTS,
    SCREEN_ADMIN_INVESTMENTS,
    SCREEN_ADMIN_CURRENCY,
    SCREEN_ADMIN_APPOINTMENTS,
    SCREEN_ADMIN_REGISTRATIONS,
    SCREEN_COUNT
} ScreenID;

typedef struct {
    void (*init)(void);
    void (*update)(void);
    void (*draw)(void);
    void (*unload)(void);
} ScreenCallbacks;

void gui_core_run(void);
void gui_set_screen(ScreenID id);

float gui_delta_time(void);
ScreenID gui_current_screen(void);

