#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <raylib.h>

#include "auth/auth.h"
#include "db/db_pool.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_account.h"
#include "gui/widgets/card.h"
#include "gui/widgets/toast.h"
#include "ipc/shared_memory.h"
#include "db/db_transaction.h"
#include "gui/widgets/button.h"
#include "utils/string_utils.h"
#include "gui/widgets/sidebar.h"
#include "threading/thread_pool.h"
#include "gui/screens/screen_user_dashboard.h"

extern ThreadPool *g_thread_pool;

static Account g_account;

static char g_balance_str[64];
static int g_data_loaded = 0;

static void load_account_work(void *arg) {
    (void)arg;
    BankSharedState *st = shm_get_state();

    if (!st || !st->is_logged_in) 
        return;

    MYSQL *conn = db_pool_acquire();

    if (!conn) 
        return;

    db_account_get_by_user(conn, st->current_user_id, &g_account);
    db_pool_release(conn);
    str_format_currency(g_account.balance, g_account.currency, g_balance_str, sizeof(g_balance_str));
    g_data_loaded = 1;
}

static void dashboard_init(void) {
    g_data_loaded = 0;
    strcpy(g_balance_str, "Loading...");
    thread_pool_submit(g_thread_pool, load_account_work, NULL);
}

static void dashboard_unload(void) {}
static void dashboard_update(void) {}

static void dashboard_draw(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float cx = THEME_SIDEBAR_WIDTH + (sw - THEME_SIDEBAR_WIDTH) * 0.5f;

    BankSharedState *st = shm_get_state();
    char welcome[128] = "Welcome";

    if (st) 
    {
        snprintf(welcome, sizeof(welcome), "Welcome, %s", st->current_username);
    }

    DrawTextEx(g_font_bold, welcome, (Vector2){THEME_SIDEBAR_WIDTH + 32, 28}, THEME_FONT_SIZE_LG, 1, THEME_TEXT_PRIMARY);
    DrawTextEx(g_font_regular, "Here's your account overview", (Vector2){THEME_SIDEBAR_WIDTH + 32, 58}, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);
    DrawLine(THEME_SIDEBAR_WIDTH, 88, sw, 88, THEME_BORDER);

    float cards_x = THEME_SIDEBAR_WIDTH + 32;
    float content_w = (float)sw - cards_x - 32;
    float card_y = 110, card_h = 120, card_gap = 24;
    float card_w = (content_w - card_gap * 2) / 3;

    Card balance_card = { {cards_x, card_y, card_w, card_h}, "Account Balance", g_balance_str, g_account.account_number, THEME_ACCENT };
    card_draw(&balance_card);

    int unread = shm_get_unread_count();
    char notif_val[16]; snprintf(notif_val, sizeof(notif_val), "%d", unread);
    Card notif_card = { 
        {cards_x + (card_w + card_gap), card_y, card_w, card_h},
        "Notifications", 
        notif_val,
        unread > 0 ? "Unread messages" : "All caught up",
        unread > 0 ? THEME_WARNING : THEME_SUCCESS
    };

    card_draw(&notif_card);

    Card acct_card = { {cards_x + (card_w + card_gap) * 2, card_y, card_w, card_h}, "Account Number", g_account.account_number, g_account.is_frozen ? "FROZEN" : "Active", g_account.is_frozen ? THEME_ERROR : THEME_SUCCESS };
    card_draw(&acct_card);

    float btn_y = card_y + card_h + 78;
    DrawLine((int)cards_x, (int)(btn_y - 46), sw - 32, (int)(btn_y - 46), THEME_BORDER);
    DrawTextEx(g_font_bold, "Quick Actions", (Vector2){cards_x, btn_y - 32}, THEME_FONT_SIZE_MD, 1, THEME_ACCENT);

    float bh = 50, bgap = 16;
    float bw = (content_w - bgap * 3) / 4;
    const char *actions[] = {
        "Deposit",
        "Withdraw",
        "Pay",
        "History"
    };

    ScreenID act_screens[] = {
        SCREEN_DEPOSIT,
        SCREEN_WITHDRAW,
        SCREEN_PAYMENTS,
        SCREEN_TRANSACTIONS
    };
    
    for (int i = 0; i < 4; i++) {
        Button b = button_make_primary(cards_x + i*(bw+bgap), btn_y, bw, bh, actions[i]);
        if (button_draw(&b)) gui_set_screen(act_screens[i]);
    }

    (void)cx; (void)sh;
}

ScreenCallbacks screen_user_dashboard_callbacks(void) {
    return (ScreenCallbacks){
        dashboard_init,
        dashboard_update,
        dashboard_draw,
        dashboard_unload
    };
}
