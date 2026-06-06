#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "db/db_pool.h"
#include "gui/gui_core.h"
#include "db/db_account.h"
#include "gui/gui_theme.h"
#include "gui/widgets/table.h"
#include "gui/widgets/toast.h"
#include "ipc/shared_memory.h"
#include "db/db_transaction.h"
#include "utils/file_dialog.h"
#include "gui/widgets/button.h"
#include "utils/string_utils.h"
#include "threading/thread_pool.h"
#include "gui/screens/screen_transactions.h"

extern ThreadPool *g_thread_pool;

#define PAGE_SIZE 20

static Table g_table;
static Transaction g_txns[TABLE_MAX_ROWS];
static Button g_btn_back, g_btn_next, g_btn_prev, g_btn_export;

static int g_page = 1;
static int g_loaded = 0;
static int g_txn_count = 0;

typedef struct { 
    uint32_t account_id; 
    int page; 
} TxnArgs;

static void load_txns(void *arg) {
    TxnArgs *ta = (TxnArgs *)arg;
    MYSQL *conn = db_pool_acquire();

    if (conn) {
        g_txn_count = 0;
        db_transaction_get_by_account(conn, ta->account_id, ta->page, PAGE_SIZE, g_txns, &g_txn_count);
        db_pool_release(conn);
    }

    g_loaded = 1;
    free(ta);
}

static void refresh(void) {
    BankSharedState *st = shm_get_state(); 
    
    if (!st) 
        return;

    MYSQL *conn = db_pool_acquire(); 
    Account acct = {0};

    if (conn) { 
        db_account_get_by_user(conn, st->current_user_id, &acct); 
        db_pool_release(conn); 
    }

    TxnArgs *ta = (TxnArgs *)malloc(sizeof(TxnArgs));

    if (!ta) 
        return; 
        
    ta->account_id = acct.account_id; 
    ta->page = g_page;
    g_loaded = 0;

    extern ThreadPool *g_thread_pool;
    thread_pool_submit(g_thread_pool, load_txns, ta);
}

static void transactions_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    const char *headers[] = {
        "Date",
        "Type",
        "Amount",
        "Balance",
        "Description"
    };

    const float widths[] = {
        0.18f,
        0.15f,
        0.15f,
        0.15f,
        0.37f
    };

    table_init(&g_table, (Rectangle){tx, 80, sw-tx-20, sh-140}, headers, widths, 5);

    g_btn_back = button_make_back(GetScreenWidth());
    g_btn_prev = button_make(tx+120, sh-50, 80, 38, "< Prev");
    g_btn_next = button_make(tx+210, sh-50, 80, 38, "Next >");
    g_btn_export = button_make_primary(sw-220, sh-50, 100, 38, "Export CSV");
    
    g_page = 1;
    refresh();
}

static void transactions_unload(void) {}

static void transactions_relayout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    table_set_bounds(&g_table, (Rectangle){ tx, 80, sw - tx - 20, sh - 140 });
    g_btn_prev.bounds.y = (float)sh - 50;
    g_btn_next.bounds.y = (float)sh - 50;
    g_btn_export.bounds = (Rectangle){ (float)sw - 220, (float)sh - 50, 100, 38 };
    g_btn_back = button_make_back(sw);
}

static void transactions_update(void) {
    transactions_relayout();

    if (g_loaded) {
        table_clear_rows(&g_table);

        for (int i = 0; i < g_txn_count; i++) {
            char date[32], amt[32], bal[32];

            str_format_datetime(g_txns[i].created_at, date, sizeof(date));
            
            snprintf(amt, sizeof(amt), "%.2f", g_txns[i].amount);
            snprintf(bal, sizeof(bal), "%.2f", g_txns[i].balance_after);

            const char *cells[] = {
                date,
                txn_type_str(g_txns[i].type),
                amt,
                bal,
                g_txns[i].description
            };

            table_set_row(&g_table, i, cells);
        }

        g_loaded = 0;
    }

    table_update(&g_table);

    if (button_draw(&g_btn_back)) 
        gui_set_screen(SCREEN_USER_DASHBOARD);

    if (button_draw(&g_btn_prev) && g_page > 1)   { 
        g_page--; 
        refresh(); 
    }

    if (button_draw(&g_btn_next) && g_txn_count == PAGE_SIZE) { 
        g_page++; 
        refresh(); 
    }

    if (button_draw(&g_btn_export)) {
        char path[512];
        if (!save_file_dialog(path, sizeof(path), "transactions.csv"))
            return;   /* user cancelled */

        FILE *f = fopen(path, "w");
        if (!f) {
            toast_error("Could not write to that location");
            return;
        }

        fprintf(f, "Date,Type,Amount,Balance,Description\n");

        for (int i = 0; i < g_txn_count; i++) {
            char date[32]; str_format_datetime(g_txns[i].created_at, date, sizeof(date));
            fprintf(f, "\"%s\",\"%s\",%.2f,%.2f,\"%s\"\n", date, txn_type_str(g_txns[i].type), g_txns[i].amount, g_txns[i].balance_after, g_txns[i].description);
        }

        fclose(f);
        toast_success("Transactions exported");
    }
}

static void transactions_draw(void) {
    int sw = GetScreenWidth();
    float tx = THEME_SIDEBAR_WIDTH + 20;
    
    DrawTextEx(g_font_bold, "Transaction History", (Vector2){tx, 30}, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    
    char pg[32]; snprintf(pg, sizeof(pg), "Page %d", g_page);
    DrawTextEx(g_font_regular, pg, (Vector2){tx + 320, 40}, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);
    (void)sw;
    
    DrawLine((int)tx, 65, sw-20, 65, THEME_BORDER);
    table_draw(&g_table);
}

ScreenCallbacks screen_transactions_callbacks(void) {
    return (ScreenCallbacks){ 
        transactions_init,
        transactions_update,
        transactions_draw,
        transactions_unload
    };
}
