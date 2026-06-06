#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "db/db_pool.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_account.h"
#include "utils/validation.h"
#include "db/db_investment.h"
#include "utils/error_codes.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/table.h"
#include "gui/widgets/toast.h"
#include "gui/widgets/button.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "gui/screens/screen_investments.h"


extern ThreadPool *g_thread_pool;

static Table g_table;
static Button g_btn_type[3];
static Button g_btn_request, g_btn_back;
static TextInput g_ti_amount, g_ti_duration;

static int g_loaded = 0;
static int g_inv_count = 0;
static int g_selected_type = 0;

static Investment g_invs[50]; 

static void load_invs(void *arg) {
    (void)arg; BankSharedState *st = shm_get_state(); 
    
    if (!st)
        return;
    
    MYSQL *conn = db_pool_acquire();
    if (!conn)
        return;
    
    db_investment_get_by_user(conn, st->current_user_id, g_invs, &g_inv_count);
    db_pool_release(conn);
    g_loaded = 1;
}

static void investments_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    const char *hdr[] = {
        "ID",
        "Type",
        "Amount",
        "Duration",
        "Status"
    };

    const float wid[] = {
        0.08f,
        0.2f,
        0.2f,
        0.17f,
        0.35f
    };

    table_init(&g_table, (Rectangle){tx, 230, sw-tx-20, sh-330}, hdr, wid, 5);

    g_btn_type[0] = button_make(tx, 90, 140, 38, "Fixed Deposit");
    g_btn_type[1] = button_make(tx+150, 90, 130, 38, "Mutual Fund");
    g_btn_type[2] = button_make(tx+290, 90, 100, 38, "Bonds");

    text_input_init(&g_ti_amount, tx, 140, 200, 40, "Amount", false);
    text_input_init(&g_ti_duration, tx+220, 140, 140, 40, "Months", false);

    g_btn_request = button_make_primary(tx+380, 140, 160, 40, "Invest");
    g_btn_back = button_make_back(GetScreenWidth());

    g_inv_count = 0;
    g_loaded = 0;

    thread_pool_submit(g_thread_pool, load_invs, NULL);
}

static void investments_unload(void) {}

static void investments_relayout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    table_set_bounds(&g_table, (Rectangle){ tx, 230, sw - tx - 20, sh - 330 });
    g_btn_back = button_make_back(sw);
}

static void investments_update(void) {
    investments_relayout();
    text_input_update(&g_ti_amount);
    text_input_update(&g_ti_duration);

    for (int i = 0; i < 3; i++) {
        if (i == g_selected_type) {
            g_btn_type[i].bg_color = THEME_ACCENT;
            g_btn_type[i].text_color = THEME_TEXT_ON_ACCENT;
        } else {
            g_btn_type[i].bg_color = THEME_BG_CARD;
            g_btn_type[i].text_color = THEME_ACCENT;
        }

        if (button_draw(&g_btn_type[i]))
            g_selected_type = i;
    }

    if (g_loaded) {
        table_clear_rows(&g_table);
        static const char *types[] = {
            "fixed_deposit",
            "mutual_fund",
            "bonds"
        };

        static const char *stats[] = {
            "pending",
            "active",
            "matured",
            "cancelled"
        };

        for (int i = 0; i < g_inv_count; i++) {
            char id[16], amt[32], dur[16];

            snprintf(id, 16, "%u", g_invs[i].investment_id);
            snprintf(amt, 32, "%.2f", g_invs[i].amount);
            snprintf(dur, 16, "%d mo", g_invs[i].duration_months);

            const char *cells[] = {
                id,
                types[g_invs[i].investment_type],
                amt,dur,stats[g_invs[i].status]
            };

            table_set_row(&g_table, i, cells);
        }

        g_loaded = 0;
    }

    table_update(&g_table);
    if (button_draw(&g_btn_request)) {
        double amt = 0;
        if (!validate_amount(g_ti_amount.buffer, &amt)) {
            toast_error("Enter a valid amount");
            return;
        }

        int dur = atoi(g_ti_duration.buffer);
        if (dur < 1) {
            toast_error("Duration must be >= 1 month");
            return;
        }

        BankSharedState *st = shm_get_state();
        MYSQL *conn = db_pool_acquire();

        Account acct = {0};

        if (conn && st)
            db_account_get_by_user(conn, st->current_user_id, &acct);
        
        Investment inv = {0};
        inv.user_id = st ? st->current_user_id : 0;
        inv.account_id = acct.account_id;

        inv.investment_type = (InvestmentType)g_selected_type;

        inv.amount = amt;
        inv.duration_months = dur;
        inv.expected_return = 5.0;

        int rc = conn ? db_investment_request(conn, &inv) : BANK_ERR_DB;
        
        if (conn)
            db_pool_release(conn);
        
        if (rc == BANK_OK) {
            toast_success("Investment request submitted!");
            thread_pool_submit(g_thread_pool, load_invs, NULL);
        } else
            toast_error(bank_strerror(rc));
    }

    if (button_draw(&g_btn_back))
        gui_set_screen(SCREEN_USER_DASHBOARD);
}

static void investments_draw(void) {
    float tx = THEME_SIDEBAR_WIDTH + 20;

    DrawTextEx(g_font_bold, "Investments", (Vector2){tx,30}, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    DrawLine((int)tx, 65, GetScreenWidth()-20, 65, THEME_BORDER);
    
    DrawTextEx(g_font_regular, "Type:", (Vector2){tx, 72}, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);
    text_input_draw(&g_ti_amount);
    text_input_draw(&g_ti_duration);
    
    button_draw(&g_btn_request);
    table_draw(&g_table);
}

ScreenCallbacks screen_investments_callbacks(void) {
    return (ScreenCallbacks){
        investments_init,
        investments_update,
        investments_draw,
        investments_unload
    };
}
