#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "db/db_pool.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_account.h"
#include "db/db_currency.h"
#include "gui/widgets/toast.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/table.h"
#include "gui/widgets/modal.h"
#include "gui/widgets/button.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "threading/notification_queue.h"
#include "gui/screens/screen_admin_currency.h"


extern ThreadPool *g_thread_pool;

static Table g_table;
static Modal g_modal;
static TextInput g_ti_rate;
static Button g_btn_approve, g_btn_reject, g_btn_back;

static int g_count = 0;
static int g_action = 0;
static int g_loaded = 0;
static CurrencyRequest g_reqs[50];


static void load_reqs(void *arg) {
    (void)arg;
    MYSQL *conn = db_pool_acquire();

    if (!conn)
        return;
    
    db_currency_get_pending(conn, g_reqs, &g_count);
    db_pool_release(conn);
    g_loaded = 1;
}

static void admin_currency_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    const char *hdr[] = {
        "ID",
        "User",
        "From",
        "To",
        "Amount"
    };

    const float wid[] = {
        0.08f,
        0.2f,
        0.15f,
        0.15f,
        0.42f
    };

    table_init(&g_table, (Rectangle){tx,80,sw-tx-20,sh-200}, hdr, wid, 5);
    text_input_init(&g_ti_rate, tx, sh-130, 160, 40, "Exchange Rate", false);
    
    g_btn_approve = button_make_primary(tx+180, sh-130, 120, 40, "Approve");
    g_btn_reject = button_make_danger(tx+310, sh-130, 100, 40, "Reject");
    g_btn_back = button_make_back(GetScreenWidth());
    
    g_count = 0;
    g_loaded = 0;
    thread_pool_submit(g_thread_pool, load_reqs, NULL);
}

static void admin_currency_unload(void) {

}

static void admin_currency_relayout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    table_set_bounds(&g_table, (Rectangle){ tx, 80, sw - tx - 20, sh - 200 });
    g_ti_rate.bounds.y = (float)sh - 130;
    g_btn_approve.bounds.y = (float)sh - 130;
    g_btn_reject.bounds.y = (float)sh - 130;
    g_btn_back = button_make_back(sw);
}

static void admin_currency_update(void) {
    admin_currency_relayout();
    text_input_update(&g_ti_rate);

    if (g_action) {
        ModalResult mr = modal_draw(&g_modal);

        if (mr == MODAL_CONFIRM) {
            int sel = table_get_selected(&g_table);

            if (sel >= 0) {
                BankSharedState *st = shm_get_state();
                MYSQL *conn = db_pool_acquire();

                if (conn && st) {
                    double rate = atof(g_ti_rate.buffer);
                    CurrencyRequestStatus cs = (g_action==1) ? CREQ_APPROVED : CREQ_REJECTED;
                    
                    db_currency_update_status(conn, g_reqs[sel].request_id, cs, st->current_user_id, rate, "");
                    
                    if (g_action == 1 && rate > 0) {
                        db_account_update_currency(conn, g_reqs[sel].account_id, g_reqs[sel].to_currency);
                    }
                    
                    db_pool_release(conn);
                    Notification n = {0};
                    
                    n.user_id = g_reqs[sel].user_id;

                    strncpy(n.type, g_action==1 ? "currency_approved" : "currency_rejected", 63);
                    snprintf(n.title, 255, "Currency exchange %s", g_action==1? "approved" : "rejected");
                    
                    notif_queue_push(&n);
                    toast_success(g_action==1 ? "Request approved!" : "Request rejected");
                    thread_pool_submit(g_thread_pool, load_reqs, NULL);
                }
            }

            g_action = 0;
        } else if (mr == MODAL_CANCEL)
            g_action = 0;
        
        return;
    }

    if (g_loaded) {
        table_clear_rows(&g_table);

        for (int i = 0; i < g_count; i++) {
            char id[16], amt[32], uid[32];

            snprintf(id,16, "%u", g_reqs[i].request_id);
            snprintf(uid,32, "User %u", g_reqs[i].user_id);
            snprintf(amt,32, "%.2f", g_reqs[i].amount);

            const char *cells[] = {
                id,uid,
                g_reqs[i].from_currency,
                g_reqs[i].to_currency,
                amt
            };

            table_set_row(&g_table, i, cells);
        }

        g_loaded = 0;
    }

    table_update(&g_table);
    int sel = table_get_selected(&g_table);

    g_btn_approve.is_disabled = g_btn_reject.is_disabled = (sel < 0);
    
    if (sel >= 0) {
        if (button_draw(&g_btn_approve)) {
            modal_open(&g_modal, "Approve", "Approve currency exchange?", "Approve", "Cancel");
            g_action=1;
        }

        if (button_draw(&g_btn_reject)) {
            modal_open(&g_modal, "Reject", "Reject this request?", "Reject", "Cancel");
            g_action=2;
        }
    }
    
    if (button_draw(&g_btn_back))
        gui_set_screen(SCREEN_ADMIN_DASHBOARD);
}

static void admin_currency_draw(void) {
    float tx = THEME_SIDEBAR_WIDTH + 20;

    DrawTextEx(g_font_bold, "Currency Exchange Requests", (Vector2){tx,30}, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    DrawLine((int)tx, 65, GetScreenWidth()-20, 65, THEME_BORDER);
    
    table_draw(&g_table);
    text_input_draw(&g_ti_rate);

    int sel = table_get_selected(&g_table);
    if (sel >= 0) {
        button_draw(&g_btn_approve);
        button_draw(&g_btn_reject);
    }

    button_draw(&g_btn_back);
}

ScreenCallbacks screen_admin_currency_callbacks(void) {
    return (ScreenCallbacks){
        admin_currency_init,
        admin_currency_update,
        admin_currency_draw,
        admin_currency_unload
    };
}
