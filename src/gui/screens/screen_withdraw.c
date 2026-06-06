#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>
#include <windows.h>

#include "db/db_pool.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_account.h"
#include "utils/validation.h"
#include "ipc/shared_memory.h"
#include "utils/error_codes.h"
#include "db/db_transaction.h"
#include "gui/widgets/modal.h"
#include "gui/widgets/toast.h"
#include "models/transaction.h"
#include "gui/widgets/button.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "gui/screens/screen_withdraw.h"


extern ThreadPool *g_thread_pool;

static Modal g_modal;
static Rectangle g_card;
static Button g_btn_ok, g_btn_back;
static TextInput g_ti_amount, g_ti_desc;

static double g_pending_amount;
static char g_pending_desc[512];

typedef enum {
    WS_IDLE,
    WS_CONFIRM,
    WS_PENDING,
    WS_DONE
} WState;

static volatile int g_result;
static volatile WState g_state;

static CRITICAL_SECTION g_cs;

typedef struct {
    uint32_t account_id;
    double amount;
    char desc[512];
} WArgs;

static void do_work(void *arg) {
    WArgs *wa = (WArgs *)arg;
    int rc = BANK_ERR_DB;

    MYSQL *conn = db_pool_acquire();
    if (conn) {
        double nb = 0;
        rc = db_account_update_balance(conn, wa->account_id, -wa->amount, &nb);

        if (rc == BANK_OK) {
            Transaction txn = {0};
            txn.account_id = wa->account_id;
            txn.type = TXN_WITHDRAWAL;
            txn.amount = wa->amount;
            txn.balance_after = nb;

            strncpy(txn.description, wa->desc[0] ? wa->desc : "Cash withdrawal", 511);
            db_transaction_insert(conn, &txn);
        }

        db_pool_release(conn);
    }

    EnterCriticalSection(&g_cs);
    g_result = rc;
    g_state = WS_DONE;
    LeaveCriticalSection(&g_cs);

    free(wa);
}

static void withdraw_layout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float cx = THEME_SIDEBAR_WIDTH + (sw - THEME_SIDEBAR_WIDTH) * 0.5f;
    
    float fw = 380.0f;
    float top = sh * 0.5f - 175;

    g_card = (Rectangle){ cx - 220, top, 440, 360 };

    g_ti_amount.bounds = (Rectangle){ cx - fw * 0.5f, top + 112, fw, 46 };
    g_ti_desc.bounds = (Rectangle){ cx - fw * 0.5f, top + 174, fw, 46 };
    g_btn_ok.bounds = (Rectangle){ cx - fw * 0.5f, top + 244, fw, 46 };
    g_btn_back = button_make_back(sw);
}

static void withdraw_init(void) {
    text_input_init(&g_ti_amount, 0, 0, 0, 0, "Amount", false);
    text_input_init(&g_ti_desc, 0, 0, 0, 0, "Description (optional)", false);
    g_btn_ok = button_make_primary(0, 0, 0, 0, "Withdraw");

    withdraw_layout();
    text_input_focus(&g_ti_amount);

    g_state = WS_IDLE;
    InitializeCriticalSection(&g_cs);
}

static void withdraw_unload(void) {
    DeleteCriticalSection(&g_cs);
}

static void withdraw_update(void) {
    withdraw_layout();

    text_input_update(&g_ti_amount);
    text_input_update(&g_ti_desc);

    if (g_state == WS_CONFIRM) {
        ModalResult mr = modal_draw(&g_modal);

        if (mr == MODAL_CONFIRM) {
            WArgs *wa = (WArgs *)malloc(sizeof(WArgs));
            if (!wa)
                return;

            BankSharedState *st = shm_get_state();
            MYSQL *conn = db_pool_acquire();

            Account acct = {0};
            if (conn && st) {
                db_account_get_by_user(conn, st->current_user_id, &acct);
                db_pool_release(conn);
            }

            wa->account_id = acct.account_id;
            wa->amount = g_pending_amount;
            strncpy(wa->desc, g_pending_desc, 511);

            g_state = WS_PENDING;
            thread_pool_submit(g_thread_pool, do_work, wa);
        } else if (mr == MODAL_CANCEL) {
            g_state = WS_IDLE;
        }

        return;
    }

    if (g_state == WS_DONE) {
        EnterCriticalSection(&g_cs);
        
        int rc = g_result;
        g_state = WS_IDLE;
        LeaveCriticalSection(&g_cs);

        if (rc == BANK_OK) {
            toast_success("Withdrawal successful!");
            text_input_clear(&g_ti_amount);
            text_input_clear(&g_ti_desc);
        } else if (rc == BANK_ERR_INSUFFICIENT) {
            toast_error("Insufficient funds");
        } else {
            toast_error(bank_strerror(rc));
        }

        return;
    }

    if (g_state == WS_IDLE) {
        if (button_draw(&g_btn_ok)) {
            double amt = 0;
            if (!validate_amount(g_ti_amount.buffer, &amt)) {
                g_ti_amount.error_msg = "Enter a valid amount";
                return;
            }

            g_ti_amount.error_msg = NULL;
            g_pending_amount = amt;
            strncpy(g_pending_desc, g_ti_desc.buffer, 511);

            char msg[128];
            snprintf(msg, sizeof(msg), "Withdraw %.2f USD?", amt);
            modal_open(&g_modal, "Confirm Withdrawal", msg, "Confirm", "Cancel");
            g_state = WS_CONFIRM;
        }

        if (button_draw(&g_btn_back))
            gui_set_screen(SCREEN_USER_DASHBOARD);
    }
}

static void withdraw_draw(void) {
    float cx = g_card.x + g_card.width * 0.5f;

    DrawRectangleRounded((Rectangle){ g_card.x + 2, g_card.y + 8, g_card.width, g_card.height }, 0.05f, 8, THEME_SHADOW);
    DrawRectangleRounded(g_card, 0.05f, 8, THEME_BG_CARD);
    DrawRectangleRoundedLines(g_card, 0.05f, 8, THEME_BORDER);

    Vector2 ts = MeasureTextEx(g_font_bold, "Withdraw Funds", THEME_FONT_SIZE_LG, 1);
    DrawTextEx(g_font_bold, "Withdraw Funds", (Vector2){ cx - ts.x * 0.5f, g_card.y + 26 }, THEME_FONT_SIZE_LG, 1, THEME_TEXT_PRIMARY);

    Vector2 ss = MeasureTextEx(g_font_regular, "Take money out of your account", THEME_FONT_SIZE_SM, 1);
    DrawTextEx(g_font_regular, "Take money out of your account", (Vector2){ cx - ss.x * 0.5f, g_card.y + 60 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);

    text_input_draw(&g_ti_amount);
    text_input_draw(&g_ti_desc);

    if (g_state == WS_PENDING) {
        float angle = (float)GetTime() * 300.0f;
        DrawCircleSector((Vector2){ cx, g_card.y + 267 }, 18, angle, angle + 270, 32, THEME_ACCENT);
    } else if (g_state != WS_CONFIRM) {
        button_draw(&g_btn_ok);
        button_draw(&g_btn_back);
    }
}

ScreenCallbacks screen_withdraw_callbacks(void) {
    return (ScreenCallbacks){ withdraw_init, withdraw_update, withdraw_draw, withdraw_unload };
}
