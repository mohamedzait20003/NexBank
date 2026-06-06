#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "db/db_pool.h"

#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_support.h"
#include "utils/error_codes.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/table.h"
#include "gui/widgets/toast.h"
#include "gui/widgets/button.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "gui/screens/screen_support.h"


extern ThreadPool *g_thread_pool;

static Table g_table;
static Button g_btn_submit, g_btn_back;
static TextInput g_ti_subject, g_ti_message;

static SupportTicket g_tickets[50]; 

static int g_count = 0;
static int g_loaded = 0;

static void load_tickets(void *arg) {
    (void)arg; BankSharedState *st = shm_get_state();
    if (!st)
        return;

    MYSQL *conn = db_pool_acquire();
    if (!conn)
        return;
    
    db_ticket_get_by_user(conn, st->current_user_id, g_tickets, &g_count);
    db_pool_release(conn); g_loaded = 1;
}

static void support_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    const char *hdr[] = {
        "ID",
        "Subject",
        "Status",
        "Created"
    };

    const float wid[] = {
        0.08f,
        0.5f,
        0.2f,
        0.22f
    };

    table_init(&g_table, (Rectangle){tx, 230, sw-tx-20, sh-320}, hdr, wid, 4);

    text_input_init(&g_ti_subject, tx, 90, 400, 40, "Subject", false);
    text_input_init(&g_ti_message, tx, 140, 500, 40, "Message", false);

    g_btn_submit = button_make_primary(tx+520, 140, 130, 40, "Submit Ticket");
    g_btn_back = button_make_back(GetScreenWidth());

    g_count = 0;
    g_loaded = 0;
    thread_pool_submit(g_thread_pool, load_tickets, NULL);
}

static void support_unload(void) {}

static void support_relayout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    table_set_bounds(&g_table, (Rectangle){ tx, 230, sw - tx - 20, sh - 320 });
    g_btn_back = button_make_back(sw);
}

static void support_update(void) {
    support_relayout();
    text_input_update(&g_ti_subject);
    text_input_update(&g_ti_message);

    if (g_loaded) {
        table_clear_rows(&g_table);

        static const char *stats[] = {
            "open",
            "in_progress",
            "resolved",
            "closed"
        };

        for (int i = 0; i < g_count; i++) {
            char id[16];
            snprintf(id, 16, "%u", g_tickets[i].ticket_id);

            const char *cells[] = {
                id,
                g_tickets[i].subject,
                stats[g_tickets[i].status],
                ""
            };

            table_set_row(&g_table, i, cells);
        }

        g_loaded = 0;
    }

    table_update(&g_table);

    if (button_draw(&g_btn_submit)) {
        if (strlen(g_ti_subject.buffer) == 0) {
            toast_error("Enter a subject");
            return;
        }

        BankSharedState *st = shm_get_state();
        MYSQL *conn = db_pool_acquire();

        SupportTicket tk = {0};
        tk.user_id = st ? st->current_user_id : 0;
        strncpy(tk.subject, g_ti_subject.buffer, 254);
        
        tk.category = TCAT_OTHER;
        tk.priority = TPRI_MEDIUM;
        tk.status = TSTAT_OPEN;

        int rc = conn ? db_ticket_create(conn, &tk) : BANK_ERR_DB;

        if (conn) {
            if (rc == BANK_OK && strlen(g_ti_message.buffer) > 0) {
                TicketMessage msg = {0};
                msg.ticket_id = (uint32_t)mysql_insert_id(conn);
                msg.sender_id = tk.user_id;

                strncpy(msg.message, g_ti_message.buffer, 4094);
                db_ticket_add_message(conn, &msg);
            }

            db_pool_release(conn);
        }

        if (rc == BANK_OK) {
            toast_success("Ticket submitted!");
            text_input_clear(&g_ti_subject);
            text_input_clear(&g_ti_message);
            thread_pool_submit(g_thread_pool, load_tickets, NULL);
        } else
            toast_error(bank_strerror(rc));
    }

    if (button_draw(&g_btn_back))
        gui_set_screen(SCREEN_USER_DASHBOARD);
}

static void support_draw(void) {
    float tx = THEME_SIDEBAR_WIDTH + 20;

    DrawTextEx(g_font_bold, "Support Center", (Vector2){tx,30}, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    DrawLine((int)tx, 65, GetScreenWidth()-20, 65, THEME_BORDER);
    text_input_draw(&g_ti_subject); text_input_draw(&g_ti_message);

    button_draw(&g_btn_submit);
    DrawTextEx(g_font_bold, "My Tickets", (Vector2){tx,200}, THEME_FONT_SIZE_MD, 1, THEME_TEXT_SECONDARY);
    table_draw(&g_table);
}

ScreenCallbacks screen_support_callbacks(void) {
    return (ScreenCallbacks){
        support_init,
        support_update,
        support_draw,
        support_unload
    };
}
