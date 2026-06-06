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
#include "utils/error_codes.h"
#include "ipc/shared_memory.h"
#include "db/db_transaction.h"
#include "gui/widgets/modal.h"
#include "gui/widgets/toast.h"
#include "gui/widgets/button.h"
#include "models/transaction.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "gui/screens/screen_payments.h"

extern ThreadPool *g_thread_pool;

static Modal g_modal;
static Rectangle g_card;
static Button g_btn_pay, g_btn_back;
static TextInput g_ti_recipient, g_ti_amount, g_ti_desc;

typedef enum {
    PS_IDLE,
    PS_CONFIRM,
    PS_PENDING,
    PS_DONE
} PState;

static volatile int g_result;
static volatile PState g_state;

static double g_pending_amt;
static CRITICAL_SECTION g_cs;
static char g_pending_rec[21];
static char g_pending_desc[512];

typedef struct {
    uint32_t from_acct;
    uint32_t to_acct;
    double amount;
    char desc[512];
} PayArgs;

static void do_pay(void *arg) {
    PayArgs *pa = (PayArgs *)arg;
    int rc = BANK_ERR_DB;

    MYSQL *conn = db_pool_acquire();
    if (conn) {
        double nb_from = 0;
        rc = db_account_update_balance(conn, pa->from_acct, -pa->amount, &nb_from);

        if (rc == BANK_OK) {
            double nb_to = 0;
            rc = db_account_update_balance(conn, pa->to_acct, pa->amount, &nb_to);

            if (rc == BANK_OK) {
                Transaction t = {0};
                t.account_id = pa->from_acct;
                t.type = TXN_TRANSFER_OUT;
                t.amount = pa->amount;
                t.balance_after = nb_from;

                strncpy(t.description, pa->desc[0] ? pa->desc : "Payment", 511);
                db_transaction_insert(conn, &t);

                t.account_id = pa->to_acct;
                t.type = TXN_TRANSFER_IN;
                t.balance_after = nb_to;
                db_transaction_insert(conn, &t);
            } else {
                db_account_update_balance(conn, pa->from_acct, pa->amount, &nb_from);
            }
        }

        db_pool_release(conn);
    }

    EnterCriticalSection(&g_cs);
    g_result = rc;
    g_state = PS_DONE;
    LeaveCriticalSection(&g_cs);

    free(pa);
}

static void payments_layout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();

    float cx = THEME_SIDEBAR_WIDTH + (sw - THEME_SIDEBAR_WIDTH) * 0.5f;
    float fw = 380.0f;
    float top = sh * 0.5f - 200;

    g_card = (Rectangle){ cx - 220, top, 440, 420 };

    g_ti_recipient.bounds = (Rectangle){ cx - fw * 0.5f, top + 100, fw, 46 };
    g_ti_amount.bounds = (Rectangle){ cx - fw * 0.5f, top + 162, fw, 46 };
    g_ti_desc.bounds = (Rectangle){ cx - fw * 0.5f, top + 224, fw, 46 };
    g_btn_pay.bounds = (Rectangle){ cx - fw * 0.5f, top + 296, fw, 46 };
    g_btn_back = button_make_back(sw);
}

static void payments_init(void) {
    text_input_init(&g_ti_recipient, 0, 0, 0, 0, "Recipient Account Number", false);
    text_input_init(&g_ti_amount, 0, 0, 0, 0, "Amount", false);
    text_input_init(&g_ti_desc, 0, 0, 0, 0, "Description", false);
    g_btn_pay = button_make_primary(0, 0, 0, 0, "Send Payment");

    payments_layout();
    text_input_focus(&g_ti_recipient);

    g_state = PS_IDLE;
    InitializeCriticalSection(&g_cs);
}

static void payments_unload(void) {
    DeleteCriticalSection(&g_cs);
}

static void payments_update(void) {
    payments_layout();

    text_input_update(&g_ti_recipient);
    text_input_update(&g_ti_amount);
    text_input_update(&g_ti_desc);

    if (g_state == PS_CONFIRM) {
        ModalResult mr = modal_draw(&g_modal);

        if (mr == MODAL_CONFIRM) {
            PayArgs *pa = (PayArgs *)malloc(sizeof(PayArgs));
            if (!pa)
                return;

            BankSharedState *st = shm_get_state();
            MYSQL *conn = db_pool_acquire();

            Account from = {0}, to = {0};
            int to_rc = BANK_ERR_NOT_FOUND;

            if (conn && st) {
                db_account_get_by_user(conn, st->current_user_id, &from);
                to_rc = db_account_get_by_number(conn, g_pending_rec, &to);
                db_pool_release(conn);
            }

            if (to_rc != BANK_OK || to.account_id == 0) {
                free(pa);
                toast_error("Recipient account not found");
                g_state = PS_IDLE;
                return;
            }

            if (to.account_id == from.account_id) {
                free(pa);
                toast_error("You can't send a payment to your own account");
                g_state = PS_IDLE;
                return;
            }

            pa->from_acct = from.account_id;
            pa->to_acct = to.account_id;
            pa->amount = g_pending_amt;
            strncpy(pa->desc, g_pending_desc, 511);

            g_state = PS_PENDING;
            thread_pool_submit(g_thread_pool, do_pay, pa);
        } else if (mr == MODAL_CANCEL) {
            g_state = PS_IDLE;
        }

        return;
    }

    if (g_state == PS_DONE) {
        EnterCriticalSection(&g_cs);
        int rc = g_result;
        g_state = PS_IDLE;
        LeaveCriticalSection(&g_cs);

        if (rc == BANK_OK) {
            toast_success("Payment sent!");
            text_input_clear(&g_ti_recipient);
            text_input_clear(&g_ti_amount);
            text_input_clear(&g_ti_desc);
        } else if (rc == BANK_ERR_INSUFFICIENT) {
            toast_error("Insufficient funds");
        } else {
            toast_error(bank_strerror(rc));
        }

        return;
    }

    if (g_state == PS_IDLE) {
        if (button_draw(&g_btn_pay)) {
            if (strlen(g_ti_recipient.buffer) == 0) {
                g_ti_recipient.error_msg = "Enter recipient account";
                return;
            }

            double amt = 0;
            if (!validate_amount(g_ti_amount.buffer, &amt)) {
                g_ti_amount.error_msg = "Enter a valid amount";
                return;
            }

            g_ti_recipient.error_msg = NULL;
            g_ti_amount.error_msg = NULL;

            g_pending_amt = amt;
            strncpy(g_pending_rec,  g_ti_recipient.buffer, 20);
            strncpy(g_pending_desc, g_ti_desc.buffer, 511);

            char msg[256];
            snprintf(msg, sizeof(msg), "Send %.2f USD to %s?", amt, g_ti_recipient.buffer);
            modal_open(&g_modal, "Confirm Payment", msg, "Send", "Cancel");
            g_state = PS_CONFIRM;
        }

        if (button_draw(&g_btn_back))
            gui_set_screen(SCREEN_USER_DASHBOARD);
    }
}

static void payments_draw(void) {
    float cx = g_card.x + g_card.width * 0.5f;

    DrawRectangleRounded((Rectangle){ g_card.x + 2, g_card.y + 8, g_card.width, g_card.height }, 0.05f, 8, THEME_SHADOW);
    DrawRectangleRounded(g_card, 0.05f, 8, THEME_BG_CARD);
    DrawRectangleRoundedLines(g_card, 0.05f, 8, THEME_BORDER);

    Vector2 ts = MeasureTextEx(g_font_bold, "Send Payment", THEME_FONT_SIZE_LG, 1);
    DrawTextEx(g_font_bold, "Send Payment", (Vector2){ cx - ts.x * 0.5f, g_card.y + 26 }, THEME_FONT_SIZE_LG, 1, THEME_TEXT_PRIMARY);

    Vector2 ss = MeasureTextEx(g_font_regular, "Transfer money to another account", THEME_FONT_SIZE_SM, 1);
    DrawTextEx(g_font_regular, "Transfer money to another account", (Vector2){ cx - ss.x * 0.5f, g_card.y + 60 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);

    text_input_draw(&g_ti_recipient);
    text_input_draw(&g_ti_amount);
    text_input_draw(&g_ti_desc);

    if (g_state == PS_PENDING) {
        float angle = (float)GetTime() * 300.0f;
        DrawCircleSector((Vector2){ cx, g_card.y + 319 }, 18, angle, angle + 270, 32, THEME_ACCENT);
    } else if (g_state != PS_CONFIRM) {
        button_draw(&g_btn_pay);
        button_draw(&g_btn_back);
    }
}

ScreenCallbacks screen_payments_callbacks(void) {
    return (ScreenCallbacks){
        payments_init,
        payments_update,
        payments_draw,
        payments_unload
    };
}
