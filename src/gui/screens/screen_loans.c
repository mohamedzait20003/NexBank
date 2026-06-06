#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "db/db_pool.h"
#include "db/db_loan.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_account.h"
#include "utils/validation.h"
#include "utils/error_codes.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/table.h"
#include "gui/widgets/toast.h"
#include "gui/widgets/button.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "gui/screens/screen_loans.h"


extern ThreadPool *g_thread_pool;


static Table g_table;
static Button g_btn_request, g_btn_back;
static TextInput g_ti_amount, g_ti_term, g_ti_purpose;


static Loan g_loans[50];

static int g_loaded = 0;
static int g_loan_count = 0;


static void load_loans(void *arg) {
    (void)arg; BankSharedState *st = shm_get_state();
    
    if (!st)
        return;
    
    MYSQL *conn = db_pool_acquire();
    if (!conn)
        return;

    db_loan_get_by_user(conn, st->current_user_id, g_loans, &g_loan_count);
    db_pool_release(conn); g_loaded = 1;
}

static void loans_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    const char *hdr[] = {
        "ID",
        "Amount",
        "Term",
        "Status",
        "Created"
    };

    const float wid[] = {
        0.08f,
        0.2f,
        0.12f,
        0.15f,
        0.45f
    };

    table_init(&g_table, (Rectangle){tx, 200, sw-tx-20, sh-320}, hdr, wid, 5);

    text_input_init(&g_ti_amount, tx, 90,  200, 40, "Amount", false);
    text_input_init(&g_ti_term, tx+220, 90, 120, 40, "Months", false);
    text_input_init(&g_ti_purpose, tx+360, 90, 300, 40, "Purpose", false);
    
    g_btn_request = button_make_primary(tx+680, 90, 140, 40, "Request Loan");
    g_btn_back = button_make_back(GetScreenWidth());

    g_loan_count = 0;
    g_loaded = 0;
    thread_pool_submit(g_thread_pool, load_loans, NULL);
}

static void loans_unload(void) {}

static void loans_relayout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    table_set_bounds(&g_table, (Rectangle){ tx, 200, sw - tx - 20, sh - 320 });
    g_btn_back = button_make_back(sw);
}

static void loans_update(void) {
    loans_relayout();
    text_input_update(&g_ti_amount);
    text_input_update(&g_ti_term);
    text_input_update(&g_ti_purpose);
    
    if (g_loaded) {
        table_clear_rows(&g_table);

        for (int i = 0; i < g_loan_count; i++) {
            char id[16], amt[32], term[16];

            snprintf(id, 16, "%u", g_loans[i].loan_id);
            snprintf(amt, 32, "%.2f", g_loans[i].amount_requested);
            snprintf(term, 16, "%d mo", g_loans[i].term_months);

            static const char *stat[] = {
                "pending",
                "approved",
                "rejected",
                "active",
                "paid_off",
                "defaulted"
            };

            const char *cells[] = {
                id,
                amt,
                term,
                stat[g_loans[i].status],
                g_loans[i].purpose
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

        int term = atoi(g_ti_term.buffer);
        if (term < 1 || term > 120) {
            toast_error("Term must be 1-120 months");
            return;
        }

        BankSharedState *st = shm_get_state();
        MYSQL *conn = db_pool_acquire();
        Account acct = {0};

        if (conn && st) {
            db_account_get_by_user(conn, st->current_user_id, &acct);
        }

        Loan lo = {0}; lo.user_id = st ? st->current_user_id : 0; lo.account_id = acct.account_id;
        lo.amount_requested = amt; lo.term_months = term;
        strncpy(lo.purpose, g_ti_purpose.buffer, 511);
        
        int rc = conn ? db_loan_request(conn, &lo) : BANK_ERR_DB;
        if (conn)
            db_pool_release(conn);

        if (rc == BANK_OK) {
            toast_success("Loan request submitted!");
            text_input_clear(&g_ti_amount);
            text_input_clear(&g_ti_term);
            text_input_clear(&g_ti_purpose);
            thread_pool_submit(g_thread_pool,load_loans, NULL);
        } else
            toast_error(bank_strerror(rc));
    }

    if (button_draw(&g_btn_back))
        gui_set_screen(SCREEN_USER_DASHBOARD);
}

static void loans_draw(void) {
    float tx = THEME_SIDEBAR_WIDTH + 20;
   
    DrawTextEx(g_font_bold, "Loan Requests", (Vector2){tx,30}, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    DrawLine((int)tx, 65, GetScreenWidth()-20, 65, THEME_BORDER);
    
    text_input_draw(&g_ti_amount);
    text_input_draw(&g_ti_term);
    text_input_draw(&g_ti_purpose);

    button_draw(&g_btn_request);
    DrawTextEx(g_font_bold, "Your Loan History", (Vector2){tx, 170}, THEME_FONT_SIZE_MD, 1, THEME_TEXT_SECONDARY);
    table_draw(&g_table);
}

ScreenCallbacks screen_loans_callbacks(void) {
    return (ScreenCallbacks){
        loans_init,
        loans_update,
        loans_draw,
        loans_unload
    };
}
