#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "db/db_pool.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_investment.h"
#include "gui/widgets/table.h"
#include "gui/widgets/modal.h"
#include "gui/widgets/toast.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/button.h"
#include "threading/thread_pool.h"
#include "threading/notification_queue.h"
#include "gui/screens/screen_admin_investments.h"


extern ThreadPool *g_thread_pool;

static Table g_table;
static Modal g_modal;
static Button g_btn_approve, g_btn_reject, g_btn_back;

static int g_count = 0;
static int g_action = 0;
static int g_loaded = 0;

static Investment g_invs[50]; 

static void load_invs(void *arg) {
    (void)arg; 
    MYSQL *conn = db_pool_acquire();
    
    if (!conn)
        return;

    db_investment_get_pending(conn, g_invs, &g_count);
    db_pool_release(conn);
    g_loaded = 1;
}

static void admin_investments_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();

    float tx = THEME_SIDEBAR_WIDTH + 20;
    const char *hdr[] = {
        "ID",
        "User",
        "Type",
        "Amount",
        "Duration"
    };

    const float wid[] = {
        0.08f,
        0.15f,
        0.2f,
        0.2f,
        0.37f
    };

    table_init(&g_table, (Rectangle){tx,80,sw-tx-20,sh-160}, hdr, wid, 5);

    g_btn_approve = button_make_primary(tx, sh-80, 120, 40, "Approve");
    g_btn_reject = button_make_danger(tx+130, sh-80, 100, 40, "Reject");
    g_btn_back = button_make_back(GetScreenWidth());

    g_count = 0;
    g_loaded = 0;
    thread_pool_submit(g_thread_pool, load_invs, NULL);
}

static void admin_investments_unload(void) {}

static void admin_investments_relayout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    table_set_bounds(&g_table, (Rectangle){ tx, 80, sw - tx - 20, sh - 160 });
    g_btn_approve.bounds.y = (float)sh - 80;
    g_btn_reject.bounds.y = (float)sh - 80;
    g_btn_back = button_make_back(sw);
}

static void admin_investments_update(void) {
    admin_investments_relayout();

    if (g_action) {
        ModalResult mr = modal_draw(&g_modal);

        if (mr == MODAL_CONFIRM) {
            int sel = table_get_selected(&g_table);

            if (sel >= 0) {
                BankSharedState *st = shm_get_state();
                MYSQL *conn = db_pool_acquire();

                if (conn && st) {
                    InvestmentStatus is = (g_action==1) ? INV_ACTIVE : INV_CANCELLED;
                    db_investment_update_status(conn, g_invs[sel].investment_id, is, st->current_user_id, "");
                    db_pool_release(conn);
                    
                    Notification n = {0};

                    n.user_id =
                    g_invs[sel].user_id;

                    strncpy(n.type, g_action==1 ? "investment_approved" : "investment_rejected",63);
                    snprintf(n.title, 255, "Investment %s", g_action==1 ? "approved":  "rejected");
                    snprintf(n.body, 511, "Your investment of %.2f has been %s", g_invs[sel].amount, g_action==1 ? "approved" : "rejected");
                    
                    notif_queue_push(&n);
                    toast_success(g_action==1 ? "Investment approved!" : "Investment rejected");
                    thread_pool_submit(g_thread_pool, load_invs, NULL);
                }
            }

            g_action = 0;
        } else if (mr == MODAL_CANCEL)
            g_action = 0;
        
        return;
    }
    if (g_loaded) {
        table_clear_rows(&g_table);

        static const char *types[] = {
            "fixed_deposit",
            "mutual_fund",
            "bonds"
        };

        for (int i = 0; i < g_count; i++) {
            char id[16], amt[32], dur[16], uid[32];

            snprintf(id,16, "%u", g_invs[i].investment_id);
            snprintf(uid,32, "User %u", g_invs[i].user_id);
            snprintf(amt,32, "%.2f", g_invs[i].amount);
            snprintf(dur,16, "%d mo", g_invs[i].duration_months);

            const char *cells[] = {
                id,
                uid,
                types[g_invs[i].investment_type],
                amt,
                dur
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
            modal_open(&g_modal, "Approve", "Approve this investment?", "Approve", "Cancel");
            g_action=1;
        }

        if (button_draw(&g_btn_reject)) {
            modal_open(&g_modal, "Reject", "Reject this investment?", "Reject", "Cancel");
            g_action=2;
        }
    }

    if (button_draw(&g_btn_back))
        gui_set_screen(SCREEN_ADMIN_DASHBOARD);
}

static void admin_investments_draw(void) {
    float tx = THEME_SIDEBAR_WIDTH + 20;

    DrawTextEx(g_font_bold, "Investment Approvals", (Vector2){tx,30}, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    DrawLine((int)tx, 65, GetScreenWidth()-20, 65, THEME_BORDER);
    
    table_draw(&g_table);
    int sel = table_get_selected(&g_table);

    if (sel >= 0) {
        button_draw(&g_btn_approve);
        button_draw(&g_btn_reject);
    }
    
    button_draw(&g_btn_back);
}

ScreenCallbacks screen_admin_investments_callbacks(void) {
    return (ScreenCallbacks){
        admin_investments_init,
        admin_investments_update,
        admin_investments_draw,
        admin_investments_unload
    };
}
