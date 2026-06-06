#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "db/db_pool.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_support.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/toast.h"
#include "gui/widgets/table.h"
#include "gui/widgets/button.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "gui/screens/screen_admin_support.h"


extern ThreadPool *g_thread_pool;

static Table g_table;
static TextInput g_ti_reply;
static Button g_btn_assign, g_btn_resolve, g_btn_reply, g_btn_back;

static int g_count = 0;
static int g_loaded = 0;
static SupportTicket g_tickets[50]; 

static void load_tickets(void *arg) {
    (void)arg;
    MYSQL *conn = db_pool_acquire();
    
    if (!conn)
        return;
    
    db_ticket_get_all(conn, g_tickets, &g_count);
    db_pool_release(conn); g_loaded = 1;
}

static void admin_support_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    const char *hdr[] = {
        "ID",
        "User",
        "Subject",
        "Priority",
        "Status"
    };

    const float wid[] = {
        0.08f,
        0.15f,
        0.35f,
        0.15f,
        0.27f
    };

    table_init(&g_table,(Rectangle){tx,80, sw-tx-20, sh-210}, hdr, wid,5);
    text_input_init(&g_ti_reply, tx, sh-90, 500, 38, "Reply message", false);

    g_btn_assign = button_make_primary(tx, sh-140, 120, 38, "Assign to Me");
    g_btn_resolve = button_make(tx+130, sh-140, 100, 38, "Resolve");
    g_btn_reply = button_make_primary(tx+520, sh-90, 100, 38, "Send Reply");
    g_btn_back = button_make_back(GetScreenWidth());

    g_count = 0;
    g_loaded = 0;
    thread_pool_submit(g_thread_pool, load_tickets, NULL);
}

static void admin_support_unload(void) {}

static void admin_support_relayout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    table_set_bounds(&g_table, (Rectangle){ tx, 80, sw - tx - 20, sh - 210 });
    g_btn_assign.bounds.y  = (float)sh - 140;
    g_btn_resolve.bounds.y = (float)sh - 140;
    g_ti_reply.bounds.y    = (float)sh - 90;
    g_btn_reply.bounds.y   = (float)sh - 90;
    g_btn_back = button_make_back(sw);
}

static void admin_support_update(void) {
    admin_support_relayout();
    text_input_update(&g_ti_reply);

    if (g_loaded) {
        table_clear_rows(&g_table);
        static const char *pris[] = {
            "low",
            "medium",
            "high",
            "critical"
        };

        static const char *stats[] = {
            "open",
            "in_progress",
            "resolved",
            "closed"
        };
        
        for (int i = 0; i < g_count; i++) {
            char id[16]; snprintf(id,16,"%u",g_tickets[i].ticket_id);

            const char *cells[] = {
                id,
                g_tickets[i].username,
                g_tickets[i].subject,
                pris[g_tickets[i].priority],
                stats[g_tickets[i].status]
            };

            table_set_row(&g_table, i, cells);
        }

        g_loaded = 0;
    }

    table_update(&g_table);
    int sel = table_get_selected(&g_table);
    g_btn_assign.is_disabled = g_btn_resolve.is_disabled = g_btn_reply.is_disabled = (sel < 0);

    if (sel >= 0) {
        if (button_draw(&g_btn_assign)) {
            BankSharedState *st = shm_get_state();
            MYSQL *conn = db_pool_acquire();
            
            if (conn && st) {
                db_ticket_update_status(conn, g_tickets[sel].ticket_id, TSTAT_IN_PROGRESS, st->current_user_id);
                db_pool_release(conn);
            }

            toast_success("Ticket assigned");
            thread_pool_submit(g_thread_pool, load_tickets, NULL);
        }

        if (button_draw(&g_btn_resolve)) {
            MYSQL *conn = db_pool_acquire();

            if (conn) {
                db_ticket_update_status(conn, g_tickets[sel].ticket_id, TSTAT_RESOLVED, 0);
                db_pool_release(conn);
            }

            toast_success("Ticket resolved");
            thread_pool_submit(g_thread_pool, load_tickets, NULL);
        }

        if (button_draw(&g_btn_reply) && strlen(g_ti_reply.buffer) > 0) {
            BankSharedState *st = shm_get_state();
            MYSQL *conn = db_pool_acquire();

            if (conn && st) {
                TicketMessage msg = {0};
                
                msg.ticket_id = g_tickets[sel].ticket_id;
                msg.sender_id = st->current_user_id;

                strncpy(msg.message, g_ti_reply.buffer, 4094);
                db_ticket_add_message(conn, &msg);
                db_pool_release(conn);
            }

            toast_success("Reply sent");
            text_input_clear(&g_ti_reply);
        }
    }

    if (button_draw(&g_btn_back))
        gui_set_screen(SCREEN_ADMIN_DASHBOARD);
}

static void admin_support_draw(void) {
    float tx = THEME_SIDEBAR_WIDTH + 20;

    DrawTextEx(g_font_bold, "Support Management", (Vector2){tx,30}, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    DrawLine((int)tx, 65, GetScreenWidth()-20, 65, THEME_BORDER);
    table_draw(&g_table);
    
    if (table_get_selected(&g_table) >= 0) {
        text_input_draw(&g_ti_reply);
        button_draw(&g_btn_assign);
        button_draw(&g_btn_resolve);
        button_draw(&g_btn_reply);
    }

    button_draw(&g_btn_back);
}

ScreenCallbacks screen_admin_support_callbacks(void) {
    return (ScreenCallbacks){
        admin_support_init,
        admin_support_update,
        admin_support_draw,
        admin_support_unload
    };
}
