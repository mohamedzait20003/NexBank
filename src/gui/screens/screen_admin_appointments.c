#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "db/db_pool.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_appointment.h"
#include "gui/widgets/table.h"
#include "gui/widgets/modal.h"
#include "gui/widgets/toast.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/button.h"
#include "threading/thread_pool.h"
#include "threading/notification_queue.h"
#include "gui/screens/screen_admin_appointments.h"

extern ThreadPool *g_thread_pool;

static Table g_table;
static Modal g_modal;
static Button g_btn_confirm, g_btn_cancel_appt, g_btn_back;

static int g_count = 0;
static int g_action = 0;
static int g_loaded = 0;

static Appointment g_appts[50];


static void load_appts(void *arg) {
    (void)arg;
    MYSQL *conn = db_pool_acquire(); 
    
    if (!conn)
        return;

    db_appointment_get_all(conn, g_appts, &g_count);
    db_pool_release(conn);
    g_loaded = 1;
}

static void admin_appts_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();

    float tx = THEME_SIDEBAR_WIDTH + 20;

    const char *hdr[] = {
        "ID",
        "User",
        "Subject",
        "Type",
        "Status"
    };

    const float wid[] = {
        0.08f,
        0.2f,
        0.35f,
        0.15f,
        0.22f
    };

    table_init(&g_table, (Rectangle){tx,80,sw-tx-20,sh-160},hdr,wid,5);

    g_btn_confirm = button_make_primary(tx, sh-80, 120, 40, "Confirm");
    g_btn_cancel_appt = button_make_danger(tx+130, sh-80, 100, 40, "Cancel");
    g_btn_back = button_make_back(GetScreenWidth());

    g_count = 0; g_loaded = 0;
    thread_pool_submit(g_thread_pool, load_appts, NULL);
}

static void admin_appts_unload(void) {}

static void admin_appts_relayout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    table_set_bounds(&g_table, (Rectangle){ tx, 80, sw - tx - 20, sh - 160 });
    g_btn_confirm.bounds.y = (float)sh - 80;
    g_btn_cancel_appt.bounds.y = (float)sh - 80;
    g_btn_back = button_make_back(sw);
}

static void admin_appts_update(void) {
    admin_appts_relayout();

    if (g_action) {
        ModalResult mr = modal_draw(&g_modal);

        if (mr == MODAL_CONFIRM) {
            int sel = table_get_selected(&g_table);

            if (sel >= 0) {
                BankSharedState *st = shm_get_state(); MYSQL *conn = db_pool_acquire();
                
                if (conn && st) {
                    AppointmentStatus as = (g_action==1) ? APPT_CONFIRMED : APPT_CANCELLED;
                    db_appointment_update_status(conn, g_appts[sel].appointment_id, as, st->current_user_id, g_appts[sel].requested_at);
                    db_pool_release(conn);
                   
                    Notification n = {0}; 
                    n.user_id = g_appts[sel].user_id;

                    strncpy(n.type, g_action==1?"appointment_confirmed":"appointment_cancelled", 63);
                    snprintf(n.title, 255, "Appointment %s", g_action==1?"confirmed":"cancelled");
                    
                    notif_queue_push(&n);
                    toast_success(g_action==1?"Appointment confirmed!":"Appointment cancelled");
                    thread_pool_submit(g_thread_pool, load_appts, NULL);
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
            "in_person",
            "video",
            "phone"
        };

        static const char *stats[] = {
            "requested",
            "confirmed",
            "cancelled",
            "completed"
        };

        for (int i = 0; i < g_count; i++) {
            char id[16]; 
            snprintf(id,16,"%u",g_appts[i].appointment_id);
            
            const char *cells[] = {
                id,
                g_appts[i].username,
                g_appts[i].subject,
                types[g_appts[i].meeting_type],
                stats[g_appts[i].status]
            };

            table_set_row(&g_table, i, cells);
        }

        g_loaded = 0;
    }

    table_update(&g_table);
    int sel = table_get_selected(&g_table);

    g_btn_confirm.is_disabled = g_btn_cancel_appt.is_disabled = (sel < 0);
    
    if (sel >= 0) {
        if (button_draw(&g_btn_confirm)) {
            modal_open(&g_modal,"Confirm","Confirm appointment?","Confirm","Back");
            g_action=1; 
        }

        if (button_draw(&g_btn_cancel_appt)) {
            modal_open(&g_modal,"Cancel","Cancel appointment?","Cancel Appt","Back");
            g_action=2;
        }
    }

    if (button_draw(&g_btn_back))
        gui_set_screen(SCREEN_ADMIN_DASHBOARD);
}

static void admin_appts_draw(void) {
    float tx = THEME_SIDEBAR_WIDTH + 20;

    DrawTextEx(g_font_bold, "Appointments", (Vector2){tx,30}, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    DrawLine((int)tx, 65, GetScreenWidth()-20, 65, THEME_BORDER);
    table_draw(&g_table);

    int sel = table_get_selected(&g_table);
    if (sel >= 0) {
        button_draw(&g_btn_confirm);
        button_draw(&g_btn_cancel_appt);
    }

    button_draw(&g_btn_back);
}

ScreenCallbacks screen_admin_appointments_callbacks(void) {
    return (ScreenCallbacks){
        admin_appts_init,
        admin_appts_update,
        admin_appts_draw,
        admin_appts_unload
    };
}
