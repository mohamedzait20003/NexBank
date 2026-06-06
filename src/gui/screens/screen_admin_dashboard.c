#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "auth/auth.h"
#include "db/db_pool.h"
#include "db/db_user.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "gui/widgets/card.h"
#include "gui/widgets/toast.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/button.h"
#include "gui/widgets/sidebar.h"
#include "threading/thread_pool.h"
#include "gui/screens/screen_admin_dashboard.h"

extern ThreadPool *g_thread_pool;

static volatile int g_pending_reg_count = -1;

static void load_pending_count(void *arg) {
    (void)arg;
    MYSQL *conn = db_pool_acquire();

    if (!conn)
        return;

    User tmp[1];
    int cnt = 0;

    if (mysql_query(conn, "SELECT COUNT(*) FROM users WHERE status='pending'") == 0) {
        MYSQL_RES *res = mysql_store_result(conn);

        if (res) {
            MYSQL_ROW row = mysql_fetch_row(res);

            if (row && row[0])
                cnt = atoi(row[0]);
            
            mysql_free_result(res);
        }
    }

    db_pool_release(conn);
    g_pending_reg_count = cnt;
    (void)tmp;
}

static void admin_dashboard_init(void) {
    g_pending_reg_count = -1;
    thread_pool_submit(g_thread_pool, load_pending_count, NULL);
}

static void admin_dashboard_unload(void) {}

/* Navigation + logout are handled by the persistent sidebar in gui_core. */
static void admin_dashboard_update(void) {}

static void admin_dashboard_draw(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight(); 
    (void)sh;

    BankSharedState *st = shm_get_state();

    DrawTextEx(g_font_bold, "Admin Dashboard", (Vector2){ THEME_SIDEBAR_WIDTH + 32, 28 }, THEME_FONT_SIZE_LG, 1, THEME_TEXT_PRIMARY);
    DrawTextEx(g_font_regular, "Bank operations at a glance", (Vector2){ THEME_SIDEBAR_WIDTH + 32, 58 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);
    DrawLine(THEME_SIDEBAR_WIDTH, 88, sw, 88, THEME_BORDER);

    float cx = THEME_SIDEBAR_WIDTH + 32;
    float cy = 110, ch = 110, gap = 20;
    float content_w = (float)sw - cx - 32;
    float cw = (content_w - gap * 3) / 4;   /* 4 stat cards fill the row */
    char dep[64], wid[64], loans[64], users[32];

    if (st && st->report_cache_ready) {
        snprintf(dep, 64, "%.2f", st->total_deposits_today);
        snprintf(wid, 64, "%.2f", st->total_withdrawals_today);
        snprintf(loans, 64, "%.2f", st->total_active_loans);
        snprintf(users, 32, "%u", st->total_user_count);
    } else {
        strcpy(dep,"—");
        strcpy(wid,"—");
        strcpy(loans,"—");
        strcpy(users,"—");
    }

    Card stats[] = {
        {{ cx, cy, cw, ch }, "Deposits Today", dep, "24h total", THEME_SUCCESS },
        {{ cx+(cw+gap), cy, cw, ch }, "Withdrawals Today", wid, "24h total", THEME_WARNING },
        {{ cx+(cw+gap)*2, cy, cw, ch }, "Active Loans", loans, "Total value", THEME_ACCENT_BLUE },
        {{ cx+(cw+gap)*3, cy, cw, ch }, "Customers", users, "Registered", THEME_ACCENT },
    };

    for (int i = 0; i < 4; i++)
        card_draw(&stats[i]);

    if (g_pending_reg_count >= 0) {
        char reg_val[16];
        snprintf(reg_val, sizeof(reg_val), "%d", g_pending_reg_count);
        
        Color reg_color = g_pending_reg_count > 0 ? THEME_ERROR : THEME_SUCCESS;
        Card reg_card = {
            { cx, cy + ch + gap, cw, ch },
            "Pending Registrations", reg_val,
            g_pending_reg_count > 0 ? "Awaiting approval" : "All clear",
            reg_color
        };

        card_draw(&reg_card);
    }

    float ny = cy + ch + gap + ch + 78;
    DrawLine((int)cx, (int)(ny - 46), sw - 32, (int)(ny - 46), THEME_BORDER);
    DrawTextEx(g_font_bold, "Pending Actions", (Vector2){ cx, ny - 32 }, THEME_FONT_SIZE_MD, 1, THEME_ACCENT);

    float bh = 48, bg = 14;
    float bw = (content_w - bg * 4) / 5;   /* 5 action buttons fill the row */
    const char *nav_labels[] = {
        "Registrations",
        "Loan Approvals",
        "Support",
        "Investments",
        "Currency"
    };

    ScreenID nav_screens[] = {
        SCREEN_ADMIN_REGISTRATIONS,
        SCREEN_ADMIN_LOANS,
        SCREEN_ADMIN_SUPPORT,
        SCREEN_ADMIN_INVESTMENTS,
        SCREEN_ADMIN_CURRENCY
    };

    for (int i = 0; i < 5; i++) {
        Button b = button_make_primary(cx + i * (bw + bg), ny, bw, bh, nav_labels[i]);
        if (button_draw(&b))
            gui_set_screen(nav_screens[i]);
    }
}

ScreenCallbacks screen_admin_dashboard_callbacks(void) {
    return (ScreenCallbacks){
        admin_dashboard_init,
        admin_dashboard_update,
        admin_dashboard_draw,
        admin_dashboard_unload
    };
}
