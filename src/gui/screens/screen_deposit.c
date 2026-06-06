#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>
#include <windows.h>

#include "db/db_pool.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_account.h"
#include "models/transaction.h"
#include "db/db_transaction.h"
#include "gui/widgets/modal.h"
#include "gui/widgets/toast.h"
#include "gui/widgets/button.h"
#include "utils/validation.h"
#include "ipc/shared_memory.h"
#include "utils/error_codes.h"
#include "utils/string_utils.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "gui/screens/screen_deposit.h"


extern ThreadPool *g_thread_pool;

static Modal g_modal;
static Rectangle g_card;
static Button g_btn_deposit, g_btn_back;
static TextInput g_ti_amount, g_ti_desc;

static double g_pending_amount = 0.0;
static char g_pending_desc[512] = {0};

typedef enum {
    DS_IDLE,
    DS_CONFIRM,
    DS_PENDING,
    DS_DONE
} DepositState;

static CRITICAL_SECTION g_cs;
static volatile int g_result = 0;
static volatile DepositState g_state  = DS_IDLE;

typedef struct {
    uint32_t account_id;
    double amount;
    char desc[512];
} DepositArgs;

static void do_deposit_work(void *arg) {
    DepositArgs *da = (DepositArgs *)arg;
    int rc = BANK_ERR_DB;

    MYSQL *conn = db_pool_acquire();
    if (conn) {
        double new_balance = 0;
        rc = db_account_update_balance(conn, da->account_id, da->amount, &new_balance);

        if (rc == BANK_OK) {
            Transaction txn = {0};
            txn.account_id = da->account_id;
            txn.type = TXN_DEPOSIT;
            txn.amount = da->amount;
            txn.balance_after = new_balance;

            strncpy(txn.description, da->desc[0] ? da->desc : "Cash deposit", 511);
            db_transaction_insert(conn, &txn);
        }

        db_pool_release(conn);
    }

    EnterCriticalSection(&g_cs);
    g_result = rc;
    g_state = DS_DONE;
    LeaveCriticalSection(&g_cs);

    free(da);
}

static void deposit_layout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();

    float cx = THEME_SIDEBAR_WIDTH + (sw - THEME_SIDEBAR_WIDTH) * 0.5f;
    float fw = 380.0f;
    float top = sh * 0.5f - 175;

    g_card = (Rectangle){ cx - 220, top, 440, 360 };

    g_ti_amount.bounds = (Rectangle){ cx - fw * 0.5f, top + 112, fw, 46 };
    g_ti_desc.bounds = (Rectangle){ cx - fw * 0.5f, top + 174, fw, 46 };
    g_btn_deposit.bounds = (Rectangle){ cx - fw * 0.5f, top + 244, fw, 46 };
    g_btn_back = button_make_back(sw);
}

static void deposit_init(void) {
    text_input_init(&g_ti_amount, 0, 0, 0, 0, "Amount (e.g. 100.00)", false);
    text_input_init(&g_ti_desc, 0, 0, 0, 0, "Description (optional)", false);
    g_btn_deposit = button_make_primary(0, 0, 0, 0, "Deposit");

    deposit_layout();
    text_input_focus(&g_ti_amount);

    g_state = DS_IDLE;
    InitializeCriticalSection(&g_cs);
}

static void deposit_unload(void) {
    DeleteCriticalSection(&g_cs);
}

static void deposit_update(void) {
    deposit_layout();
    text_input_update(&g_ti_amount);
    text_input_update(&g_ti_desc);

    if (g_state == DS_CONFIRM) {
        ModalResult mr = modal_draw(&g_modal);

        if (mr == MODAL_CONFIRM) {
            DepositArgs *da = (DepositArgs *)malloc(sizeof(DepositArgs));
            if (!da)
                return;

            BankSharedState *st = shm_get_state();
            MYSQL *conn = db_pool_acquire();

            Account acct = {0};
            if (conn && st) {
                db_account_get_by_user(conn, st->current_user_id, &acct);
                db_pool_release(conn);
            }

            da->account_id = acct.account_id;
            da->amount = g_pending_amount;
            strncpy(da->desc, g_pending_desc, 511);

            g_state = DS_PENDING;
            thread_pool_submit(g_thread_pool, do_deposit_work, da);
        } else if (mr == MODAL_CANCEL) {
            g_state = DS_IDLE;
        }

        return;
    }

    if (g_state == DS_DONE) {
        EnterCriticalSection(&g_cs);

        int rc = g_result;
        g_state = DS_IDLE;
        LeaveCriticalSection(&g_cs);

        if (rc == BANK_OK) {
            toast_success("Deposit successful!");
            text_input_clear(&g_ti_amount);
            text_input_clear(&g_ti_desc);
        } else {
            toast_error(bank_strerror(rc));
        }

        return;
    }

    if (g_state == DS_IDLE) {
        if (button_draw(&g_btn_deposit)) {
            double amt = 0;
            if (!validate_amount(g_ti_amount.buffer, &amt)) {
                g_ti_amount.error_msg = "Enter a valid positive amount";
                return;
            }

            g_ti_amount.error_msg = NULL;
            g_pending_amount = amt;
            strncpy(g_pending_desc, g_ti_desc.buffer, 511);

            char msg[128];
            snprintf(msg, sizeof(msg), "Deposit %.2f %s?", amt, "USD");
            modal_open(&g_modal, "Confirm Deposit", msg, "Confirm", "Cancel");
            g_state = DS_CONFIRM;
        }

        if (button_draw(&g_btn_back))
            gui_set_screen(SCREEN_USER_DASHBOARD);
    }
}

static void deposit_draw(void) {
    float cx = g_card.x + g_card.width * 0.5f;

    DrawRectangleRounded((Rectangle){ g_card.x + 2, g_card.y + 8, g_card.width, g_card.height }, 0.05f, 8, THEME_SHADOW);
    DrawRectangleRounded(g_card, 0.05f, 8, THEME_BG_CARD);
    DrawRectangleRoundedLines(g_card, 0.05f, 8, THEME_BORDER);

    Vector2 ts = MeasureTextEx(g_font_bold, "Deposit Funds", THEME_FONT_SIZE_LG, 1);
    DrawTextEx(g_font_bold, "Deposit Funds", (Vector2){ cx - ts.x * 0.5f, g_card.y + 26 }, THEME_FONT_SIZE_LG, 1, THEME_TEXT_PRIMARY);

    Vector2 ss = MeasureTextEx(g_font_regular, "Add money to your account", THEME_FONT_SIZE_SM, 1);
    DrawTextEx(g_font_regular, "Add money to your account", (Vector2){ cx - ss.x * 0.5f, g_card.y + 60 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);

    text_input_draw(&g_ti_amount);
    text_input_draw(&g_ti_desc);

    if (g_state == DS_PENDING) {
        float angle = (float)GetTime() * 300.0f;
        DrawCircleSector((Vector2){ cx, g_card.y + 267 }, 18, angle, angle + 270, 32, THEME_ACCENT);
    } else if (g_state != DS_CONFIRM) {
        button_draw(&g_btn_deposit);
        button_draw(&g_btn_back);
    }
}

ScreenCallbacks screen_deposit_callbacks(void) {
    return (ScreenCallbacks){
        deposit_init,
        deposit_update,
        deposit_draw,
        deposit_unload
    };
}
