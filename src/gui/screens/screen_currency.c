#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "db/db_pool.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_account.h"
#include "db/db_currency.h"
#include "utils/validation.h"
#include "utils/error_codes.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/table.h"
#include "gui/widgets/toast.h"
#include "gui/widgets/button.h"
#include "gui/widgets/dropdown.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "gui/screens/screen_currency.h"

extern ThreadPool *g_thread_pool;

static Table     g_table;
static TextInput g_ti_amount;
static Dropdown  g_dd_from, g_dd_to;
static Button    g_btn_request, g_btn_back;

static int g_count = 0;
static int g_loaded = 0;

static CurrencyRequest g_reqs[50];

static const char *g_currencies[] = {
    "USD", "EUR", "GBP", "EGP", "JPY", "CHF",
    "CAD", "AUD", "CNY", "SAR", "AED", "INR"
};
#define CURRENCY_COUNT ((int)(sizeof(g_currencies) / sizeof(g_currencies[0])))

/* Pick any currency index other than 'avoid' (keeps From and To distinct). */
static int other_currency(int avoid) {
    return avoid == 0 ? 1 : 0;
}

static void load_reqs(void *arg) {
    (void)arg;
    BankSharedState *st = shm_get_state();
    if (!st)
        return;

    MYSQL *conn = db_pool_acquire();
    if (!conn)
        return;

    db_currency_get_by_user(conn, st->current_user_id, g_reqs, &g_count);
    db_pool_release(conn);
    g_loaded = 1;
}

static void currency_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    const char *hdr[] = { "ID", "From", "To", "Amount", "Status" };
    const float wid[] = { 0.1f, 0.15f, 0.15f, 0.2f, 0.4f };
    table_init(&g_table, (Rectangle){ tx, 314, sw - tx - 20, sh - 394 }, hdr, wid, 5);

    dropdown_init(&g_dd_from, (Rectangle){ tx + 20,  120, 150, 42 }, g_currencies, CURRENCY_COUNT, 0);
    dropdown_init(&g_dd_to,   (Rectangle){ tx + 210, 120, 150, 42 }, g_currencies, CURRENCY_COUNT, 1);

    text_input_init(&g_ti_amount, tx + 400, 120, 180, 42, "Amount", false);
    g_btn_request = button_make_primary(tx + 20, 196, 240, 44, "Request Exchange");
    g_btn_back = button_make_back(GetScreenWidth());

    g_count = 0;
    g_loaded = 0;
    thread_pool_submit(g_thread_pool, load_reqs, NULL);
}

static void currency_unload(void) {}

static void currency_relayout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    table_set_bounds(&g_table, (Rectangle){ tx, 314, sw - tx - 20, sh - 394 });
    g_btn_back = button_make_back(sw);
}

static void currency_update(void) {
    currency_relayout();

    bool was_open = g_dd_from.is_open || g_dd_to.is_open;

    bool ch_from = dropdown_update(&g_dd_from);
    if (g_dd_from.is_open)
        g_dd_to.is_open = false;

    bool ch_to = dropdown_update(&g_dd_to);
    if (g_dd_to.is_open)
        g_dd_from.is_open = false;

    /* Keep From and To distinct. */
    if (ch_from && g_dd_from.selected == g_dd_to.selected)
        g_dd_to.selected = other_currency(g_dd_from.selected);
    if (ch_to && g_dd_to.selected == g_dd_from.selected)
        g_dd_from.selected = other_currency(g_dd_to.selected);

    /* Swallow the click when a dropdown was open so it doesn't also hit the
       Request button sitting underneath the option list. */
    bool consume = was_open || g_dd_from.is_open || g_dd_to.is_open;

    text_input_update(&g_ti_amount);

    if (g_loaded) {
        table_clear_rows(&g_table);

        static const char *stats[] = { "pending", "approved", "rejected" };

        for (int i = 0; i < g_count; i++) {
            char id[16], amt[32];
            snprintf(id, 16, "%u", g_reqs[i].request_id);
            snprintf(amt, 32, "%.2f", g_reqs[i].amount);

            const char *cells[] = {
                id,
                g_reqs[i].from_currency,
                g_reqs[i].to_currency,
                amt,
                stats[g_reqs[i].status]
            };

            table_set_row(&g_table, i, cells);
        }

        g_loaded = 0;
    }

    table_update(&g_table);

    if (!consume && button_draw(&g_btn_request)) {
        double amt = 0;
        if (!validate_amount(g_ti_amount.buffer, &amt)) {
            toast_error("Enter a valid amount");
            return;
        }

        BankSharedState *st = shm_get_state();
        MYSQL *conn = db_pool_acquire();

        Account acct = {0};
        if (conn && st)
            db_account_get_by_user(conn, st->current_user_id, &acct);

        CurrencyRequest req = {0};
        req.user_id = st ? st->current_user_id : 0;
        req.account_id = acct.account_id;
        strncpy(req.from_currency, g_currencies[g_dd_from.selected], 3);
        strncpy(req.to_currency,   g_currencies[g_dd_to.selected], 3);
        req.amount = amt;

        int rc = conn ? db_currency_request(conn, &req) : BANK_ERR_DB;
        if (conn)
            db_pool_release(conn);

        if (rc == BANK_OK) {
            toast_success("Currency exchange request submitted!");
            text_input_clear(&g_ti_amount);
            thread_pool_submit(g_thread_pool, load_reqs, NULL);
        } else {
            toast_error(bank_strerror(rc));
        }
    }

    if (!consume && button_draw(&g_btn_back))
        gui_set_screen(SCREEN_USER_DASHBOARD);
}

static void currency_draw(void) {
    int sw = GetScreenWidth();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    DrawTextEx(g_font_bold, "Currency Exchange", (Vector2){ tx, 30 }, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    DrawLine((int)tx, 65, sw - 20, 65, THEME_BORDER);

    /* Converter card */
    Rectangle card = { tx, 80, 600, 180 };
    DrawRectangleRounded((Rectangle){ card.x + 1, card.y + 4, card.width, card.height }, 0.04f, 8, THEME_SHADOW);
    DrawRectangleRounded(card, 0.04f, 8, THEME_BG_CARD);
    DrawRectangleRoundedLines(card, 0.04f, 8, THEME_BORDER);

    DrawTextEx(g_font_bold, "From",   (Vector2){ tx + 20,  98 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);
    DrawTextEx(g_font_bold, "To",     (Vector2){ tx + 210, 98 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);
    DrawTextEx(g_font_bold, "Amount", (Vector2){ tx + 400, 98 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);

    DrawTextEx(g_font_bold, "->", (Vector2){ tx + 182, 130 }, THEME_FONT_SIZE_MD, 1, THEME_TEXT_MUTED);

    dropdown_draw(&g_dd_from);
    dropdown_draw(&g_dd_to);
    text_input_draw(&g_ti_amount);
    button_draw(&g_btn_request);

    DrawTextEx(g_font_bold, "My Requests", (Vector2){ tx, 284 }, THEME_FONT_SIZE_MD, 1, THEME_TEXT_SECONDARY);
    table_draw(&g_table);
    button_draw(&g_btn_back);

    /* Option lists paint on top of everything else. */
    dropdown_draw_popup(&g_dd_from);
    dropdown_draw_popup(&g_dd_to);
}

ScreenCallbacks screen_currency_callbacks(void) {
    return (ScreenCallbacks){ currency_init, currency_update, currency_draw, currency_unload };
}
