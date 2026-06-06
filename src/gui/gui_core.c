#include <string.h>

#include "auth/auth.h"
#include "utils/logger.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/toast.h"
#include "gui/widgets/modal.h"
#include "gui/widgets/sidebar.h"
#include "gui/screens/screen_login.h"
#include "gui/screens/screen_loans.h"
#include "gui/screens/screen_splash.h"
#include "gui/screens/screen_deposit.h"
#include "gui/screens/screen_support.h"
#include "gui/screens/screen_currency.h"
#include "gui/screens/screen_register.h"
#include "gui/screens/screen_withdraw.h"
#include "gui/screens/screen_payments.h"
#include "gui/screens/screen_investments.h"
#include "gui/screens/screen_admin_loans.h"
#include "gui/screens/screen_transactions.h"
#include "gui/screens/screen_admin_support.h"
#include "gui/screens/screen_admin_reports.h"
#include "gui/screens/screen_admin_currency.h"
#include "gui/screens/screen_user_dashboard.h"
#include "gui/screens/screen_admin_dashboard.h"
#include "gui/screens/screen_admin_investments.h"
#include "gui/screens/screen_admin_appointments.h"
#include "gui/screens/screen_admin_registrations.h"

#define TARGET_FPS 60
#define WINDOW_WIDTH 1280
#define WINDOW_HEIGHT 800
#define WINDOW_TITLE "NexBank"


static Sidebar g_nav;
static ScreenID g_current = SCREEN_SPLASH;
static ScreenCallbacks g_screens[SCREEN_COUNT];


ToastManager g_toasts;

static float g_dt = 0.0f;
static int g_nav_role = -1;

static const ScreenID USER_NAV[] = {
    SCREEN_USER_DASHBOARD,
    SCREEN_DEPOSIT,
    SCREEN_WITHDRAW,
    SCREEN_PAYMENTS,
    SCREEN_TRANSACTIONS,
    SCREEN_LOANS,
    SCREEN_INVESTMENTS,
    SCREEN_SUPPORT,
    SCREEN_CURRENCY
};

static const char *USER_NAV_LABELS[] = {
    "Dashboard",
    "Deposit",
    "Withdraw",
    "Payments",
    "Transactions",
    "Loans",
    "Investments",
    "Support",
    "Currency"
};

static const ScreenID ADMIN_NAV[] = {
    SCREEN_ADMIN_DASHBOARD,
    SCREEN_ADMIN_REGISTRATIONS,
    SCREEN_ADMIN_LOANS,
    SCREEN_ADMIN_SUPPORT,
    SCREEN_ADMIN_REPORTS,
    SCREEN_ADMIN_INVESTMENTS,
    SCREEN_ADMIN_CURRENCY,
    SCREEN_ADMIN_APPOINTMENTS
};

static const char *ADMIN_NAV_LABELS[] = {
    "Dashboard",
    "Registrations",
    "Loans",
    "Support",
    "Reports",
    "Investments",
    "Currency",
    "Appointments"
};

static bool is_app_screen(ScreenID id) {
    return id != SCREEN_SPLASH && id != SCREEN_LOGIN && id != SCREEN_REGISTER;
}

static void nav_build(int role) {
    sidebar_init(&g_nav, 0, 0, THEME_SIDEBAR_WIDTH, (float)GetScreenHeight(), role ? "NexBank Admin" : "NexBank");

    const char **labels = role ? ADMIN_NAV_LABELS : USER_NAV_LABELS;
    int count = role ? (int)(sizeof(ADMIN_NAV) / sizeof(ADMIN_NAV[0])) : (int)(sizeof(USER_NAV)  / sizeof(USER_NAV[0]));

    for (int i = 0; i < count; i++)
        sidebar_add_item(&g_nav, labels[i], NULL);
}

static void nav_render(void) {
    BankSharedState *st = shm_get_state();
    int role = (st && strcmp(st->current_role, "admin") == 0) ? 1 : 0;

    if (role != g_nav_role) {
        nav_build(role);
        g_nav_role = role;
    }

    const ScreenID *map = role ? ADMIN_NAV : USER_NAV;
    int count = g_nav.item_count;

    g_nav.bounds.height = (float)GetScreenHeight();
    for (int i = 0; i < count; i++) {
        if (map[i] == g_current) {
            g_nav.selected_index = i;
            break;
        }
    }

    int clicked = sidebar_draw(&g_nav);

    if (clicked == SIDEBAR_LOGOUT) {
        if (st)
            auth_logout(st->session_token);
        
        shm_clear_session();
        gui_set_screen(SCREEN_LOGIN);
    } else if (clicked >= 0 && clicked < count && map[clicked] != g_current) {
        gui_set_screen(map[clicked]);
    }
}

static void register_screens(void) {
    g_screens[SCREEN_SPLASH] = screen_splash_callbacks();

    g_screens[SCREEN_LOGIN] = screen_login_callbacks();
    g_screens[SCREEN_REGISTER] = screen_register_callbacks();

    g_screens[SCREEN_USER_DASHBOARD] = screen_user_dashboard_callbacks();
    g_screens[SCREEN_DEPOSIT] = screen_deposit_callbacks();
    g_screens[SCREEN_WITHDRAW] = screen_withdraw_callbacks();
    g_screens[SCREEN_PAYMENTS] = screen_payments_callbacks();
    g_screens[SCREEN_TRANSACTIONS] = screen_transactions_callbacks();
    g_screens[SCREEN_LOANS] = screen_loans_callbacks();
    g_screens[SCREEN_INVESTMENTS] = screen_investments_callbacks();
    g_screens[SCREEN_SUPPORT] = screen_support_callbacks();
    g_screens[SCREEN_CURRENCY] = screen_currency_callbacks();

    g_screens[SCREEN_ADMIN_DASHBOARD] = screen_admin_dashboard_callbacks();
    g_screens[SCREEN_ADMIN_LOANS] = screen_admin_loans_callbacks();
    g_screens[SCREEN_ADMIN_SUPPORT] = screen_admin_support_callbacks();
    g_screens[SCREEN_ADMIN_REPORTS] = screen_admin_reports_callbacks();
    g_screens[SCREEN_ADMIN_INVESTMENTS] = screen_admin_investments_callbacks();
    g_screens[SCREEN_ADMIN_CURRENCY] = screen_admin_currency_callbacks();
    g_screens[SCREEN_ADMIN_APPOINTMENTS] = screen_admin_appointments_callbacks();
    g_screens[SCREEN_ADMIN_REGISTRATIONS] = screen_admin_registrations_callbacks();
}

void gui_set_screen(ScreenID id) {
    if (id == g_current)
        return;

    if (g_screens[g_current].unload)
        g_screens[g_current].unload();

    g_current = id;
    LOG_INFO("Screen → %d", id);

    if (g_screens[g_current].init)
        g_screens[g_current].init();
}

ScreenID gui_current_screen(void) {
    return g_current;
}

float gui_delta_time(void) {
    return g_dt;
}

void gui_core_run(void) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, WINDOW_TITLE);
    
    SetWindowMinSize(1024, 700);
    SetTargetFPS(TARGET_FPS);

    SetWindowIcon(LoadImage("assets/icons/bank_logo.png"));

    theme_load_fonts();
    toast_manager_init(&g_toasts);
    register_screens();

    if (g_screens[SCREEN_SPLASH].init)
        g_screens[SCREEN_SPLASH].init();

    while (!WindowShouldClose() && !shm_is_shutdown_requested()) {
        g_dt = GetFrameTime();

        if (g_screens[g_current].update)
            g_screens[g_current].update();

        toast_manager_update(&g_toasts, g_dt);

        BeginDrawing();
        ClearBackground(THEME_BG_PRIMARY);

        if (g_screens[g_current].draw)
            g_screens[g_current].draw();

        if (is_app_screen(g_current))
            nav_render();

        modal_render_top();
        toast_manager_draw(&g_toasts);
        EndDrawing();
    }

    if (g_screens[g_current].unload)
        g_screens[g_current].unload();
        
    theme_unload_fonts();
    CloseWindow();
}
