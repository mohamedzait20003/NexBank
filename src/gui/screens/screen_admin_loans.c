#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "db/db_pool.h"
#include "db/db_loan.h"
#include "gui/gui_core.h"
#include "db/db_account.h"
#include "gui/gui_theme.h"
#include "db/db_transaction.h"
#include "gui/widgets/table.h"
#include "gui/widgets/modal.h"
#include "gui/widgets/toast.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/button.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "threading/notification_queue.h"
#include "gui/screens/screen_admin_loans.h"


extern ThreadPool *g_thread_pool;

static Table g_table;
static Modal g_modal;
static TextInput g_ti_notes, g_ti_rate;
static Button g_btn_approve, g_btn_reject, g_btn_back;

static int g_count = 0;
static int g_action = 0;
static int g_loaded = 0;

static Loan g_loans[50]; 

static void load_loans(void *arg) {
    (void)arg; MYSQL *conn = db_pool_acquire(); if (!conn) return;
    db_loan_get_pending(conn, g_loans, &g_count); db_pool_release(conn); g_loaded = 1;
}

static void admin_loans_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;
    const char *hdr[] = {"ID","User","Amount","Term","Purpose"};
    const float wid[] = {0.08f,0.15f,0.15f,0.1f,0.52f};
    table_init(&g_table,(Rectangle){tx,80,sw-tx-20,sh-210},hdr,wid,5);
    g_btn_approve = button_make_primary(tx, sh-140, 120, 38, "Approve");
    g_btn_reject  = button_make_danger(tx+130, sh-140, 100, 38, "Reject");
    g_btn_back    = button_make_back(GetScreenWidth());
    text_input_init(&g_ti_rate,  tx, sh-90, 140, 38, "Interest Rate %", false);
    text_input_init(&g_ti_notes, tx+160, sh-90, 400, 38, "Admin Notes", false);
    g_count = 0; g_loaded = 0;
    thread_pool_submit(g_thread_pool, load_loans, NULL);
}
static void admin_loans_unload(void) {}

static void admin_loans_relayout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    table_set_bounds(&g_table, (Rectangle){ tx, 80, sw - tx - 20, sh - 210 });
    g_btn_approve.bounds.y = (float)sh - 140;
    g_btn_reject.bounds.y  = (float)sh - 140;
    g_ti_rate.bounds.y = (float)sh - 90;
    g_ti_notes.bounds.y = (float)sh - 90;
    g_btn_back = button_make_back(sw);
}

static void admin_loans_update(void) {
    admin_loans_relayout();
    text_input_update(&g_ti_rate); text_input_update(&g_ti_notes);
    if (g_action != 0) {
        ModalResult mr = modal_draw(&g_modal);
        if (mr == MODAL_CONFIRM) {
            int sel = table_get_selected(&g_table);
            if (sel >= 0 && sel < g_count) {
                BankSharedState *st = shm_get_state(); MYSQL *conn = db_pool_acquire();
                if (conn && st) {
                    double rate = atof(g_ti_rate.buffer);
                    LoanStatus ls = (g_action == 1) ? LOAN_APPROVED : LOAN_REJECTED;
                    /* Mark active if approved */
                    if (g_action == 1) ls = LOAN_ACTIVE;
                    db_loan_update_status(conn, g_loans[sel].loan_id, ls,
                                          st->current_user_id, g_ti_notes.buffer,
                                          g_loans[sel].amount_requested, rate,
                                          g_loans[sel].term_months);
                    /* Disburse if approved */
                    if (g_action == 1) {
                        double nb = 0;
                        db_account_update_balance(conn, g_loans[sel].account_id, g_loans[sel].amount_requested, &nb);
                        Transaction txn = {0}; txn.account_id = g_loans[sel].account_id;
                        txn.type = TXN_LOAN_DISBURSEMENT; txn.amount = g_loans[sel].amount_requested; txn.balance_after = nb;
                        strncpy(txn.description, "Loan disbursement", 511);
                        db_transaction_insert(conn, &txn);
                    }
                    db_pool_release(conn);
                    /* Notify user */
                    Notification n = {0}; n.user_id = g_loans[sel].user_id;
                    strncpy(n.type, g_action==1?"loan_approved":"loan_rejected", 63);
                    snprintf(n.title, 255, "Loan %s", g_action==1?"approved":"rejected");
                    snprintf(n.body, 511, "Your loan of %.2f has been %s", g_loans[sel].amount_requested, g_action==1?"approved":"rejected");
                    notif_queue_push(&n);
                    toast_success(g_action==1?"Loan approved and disbursed!":"Loan rejected");
                    thread_pool_submit(g_thread_pool, load_loans, NULL);
                }
            }
            g_action = 0;
        } else if (mr == MODAL_CANCEL) g_action = 0;
        return;
    }
    if (g_loaded) {
        table_clear_rows(&g_table);
        for (int i = 0; i < g_count; i++) {
            char id[16], amt[32], term[16];
            snprintf(id,16,"%u",g_loans[i].loan_id);
            snprintf(amt,32,"%.2f",g_loans[i].amount_requested);
            snprintf(term,16,"%d mo",g_loans[i].term_months);
            char uid[32]; snprintf(uid,32,"User %u",g_loans[i].user_id);
            const char *cells[] = {id,uid,amt,term,g_loans[i].purpose};
            table_set_row(&g_table, i, cells);
        }
        g_loaded = 0;
    }
    table_update(&g_table);
    int sel = table_get_selected(&g_table);
    g_btn_approve.is_disabled = g_btn_reject.is_disabled = (sel < 0);
    if (!g_btn_approve.is_disabled) {
        if (button_draw(&g_btn_approve)) {
            char msg[256]; snprintf(msg,256,"Approve loan of %.2f?", sel>=0 ? g_loans[sel].amount_requested : 0);
            modal_open(&g_modal,"Approve Loan",msg,"Approve","Cancel"); g_action = 1;
        }
        if (button_draw(&g_btn_reject)) {
            modal_open(&g_modal,"Reject Loan","Reject this loan request?","Reject","Cancel"); g_action = 2;
        }
    }
    if (button_draw(&g_btn_back)) gui_set_screen(SCREEN_ADMIN_DASHBOARD);
}

static void admin_loans_draw(void) {
    float tx = THEME_SIDEBAR_WIDTH + 20;
    DrawTextEx(g_font_bold, "Loan Approvals", (Vector2){tx,30}, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    DrawLine((int)tx, 65, GetScreenWidth()-20, 65, THEME_BORDER);
    table_draw(&g_table);
    text_input_draw(&g_ti_rate); text_input_draw(&g_ti_notes);
    button_draw(&g_btn_back);
    if (table_get_selected(&g_table) >= 0) { button_draw(&g_btn_approve); button_draw(&g_btn_reject); }
}

ScreenCallbacks screen_admin_loans_callbacks(void) {
    return (ScreenCallbacks){ admin_loans_init, admin_loans_update, admin_loans_draw, admin_loans_unload };
}
