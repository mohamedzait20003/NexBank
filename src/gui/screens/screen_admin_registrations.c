#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>
#include <windows.h>

#include "db/db_pool.h"
#include "db/db_user.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "db/db_account.h"
#include "utils/error_codes.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/table.h"
#include "gui/widgets/modal.h"
#include "gui/widgets/toast.h"
#include "gui/widgets/button.h"
#include "utils/string_utils.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "threading/notification_queue.h"
#include "gui/screens/screen_admin_registrations.h"


extern ThreadPool *g_thread_pool;

static Table g_table;
static Button g_btn_back;
static Button g_btn_reject;
static Button g_btn_approve;
static Modal g_modal_reject;
static Modal g_modal_approve;
static TextInput g_ti_reason;

static User g_pending[200];

static int g_loaded = 0;
static int g_loading = 0;
static int g_pending_count = 0;


typedef enum { 
    RA_IDLE,
    RA_CONFIRM_APPROVE,
    RA_CONFIRM_REJECT,
    RA_WORKING
} RegAction;

static volatile int g_work_result = 0;
static volatile RegAction g_action = RA_IDLE;

static CRITICAL_SECTION g_cs;
static uint32_t g_selected_user_id = 0;

typedef struct {
    uint32_t user_id;
    int approve;
    char reason[256];
} WorkArgs;

static void do_registration_action(void *arg) {
    WorkArgs *wa = (WorkArgs *)arg;
    int rc = BANK_ERR_DB;

    MYSQL *conn = db_pool_acquire();
    if (conn) {
        if (wa->approve) {
            rc = db_user_approve(conn, wa->user_id);

            if (rc == BANK_OK)
                rc = db_account_create(conn, wa->user_id);
        } else {
            rc = db_user_reject(conn, wa->user_id, wa->reason);
        }

        db_pool_release(conn);
    }

    if (rc == BANK_OK) {
        Notification n; memset(&n, 0, sizeof(n));
        n.user_id = wa->user_id;

        if (wa->approve) {
            strncpy(n.type, "registration_approved", 63);
            strncpy(n.title, "Account Approved", 254);
            strncpy(n.body, "Your registration has been approved. You can now log in.", 511);
        } else {
            strncpy(n.type, "registration_rejected", 63);
            strncpy(n.title, "Account Rejected", 254);

            if (wa->reason[0])
                snprintf(n.body, 511, "Your registration was rejected: %s", wa->reason);
            else
                strncpy(n.body, "Your registration was rejected by the bank.", 511);
        }

        notif_queue_push(&n);
    }

    EnterCriticalSection(&g_cs);
    g_work_result = rc;
    g_action = RA_IDLE;
    LeaveCriticalSection(&g_cs);

    free(wa);
}

static void load_pending(void *arg) {
    (void)arg;
    MYSQL *conn = db_pool_acquire();

    if (!conn) {
        g_loading = 0;
        return;
    }

    g_pending_count = 0;
    db_user_get_pending(conn, g_pending, &g_pending_count);
    db_pool_release(conn);
    
    g_loaded = 1;
    g_loading = 0;
}

static void refresh(void) {
    g_loaded = 0;
    g_loading = 1;
    thread_pool_submit(g_thread_pool, load_pending, NULL);
}

static void populate_table(void) {
    table_clear_rows(&g_table);

    for (int i = 0; i < g_pending_count; i++) {
        char id[16];
        snprintf(id, sizeof(id), "%u", g_pending[i].user_id);
        
        const char *cells[] = {
            id,
            g_pending[i].username,
            g_pending[i].email,
            g_pending[i].full_name,
            g_pending[i].phone
        };

        table_set_row(&g_table, i, cells);
    }
}

static void reg_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    const char *headers[] = {
        "ID",
        "Username",
        "Email",
        "Full Name",
        "Phone"
    };

    const float widths[] = {
        0.07f,
        0.15f,
        0.28f,
        0.28f,
        0.22f
    };

    table_init(&g_table, (Rectangle){ tx, 80, sw - tx - 20, sh - 200 }, headers, widths, 5);

    g_btn_approve = button_make_primary(tx, sh - 140, 130, 42, "Approve");
    g_btn_reject = button_make_danger (tx + 145, sh - 140, 110, 42, "Reject");
    g_btn_back = button_make_back(GetScreenWidth());

    text_input_init(&g_ti_reason, tx, sh - 85, 500, 42, "Rejection reason (optional)", false);

    g_action = RA_IDLE;
    g_selected_user_id = 0;
    g_pending_count = 0;
    g_loaded = 0;

    InitializeCriticalSection(&g_cs);
    refresh();
}

static void reg_unload(void) {
    DeleteCriticalSection(&g_cs);
}

static void reg_relayout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    table_set_bounds(&g_table, (Rectangle){ tx, 80, sw - tx - 20, sh - 200 });
    g_btn_approve.bounds.y = (float)sh - 140;
    g_btn_reject.bounds.y = (float)sh - 140;
    g_ti_reason.bounds.y = (float)sh - 85;
    g_btn_back = button_make_back(sw);
}

static void reg_update(void) {
    reg_relayout();

    EnterCriticalSection(&g_cs);
    int cur_action = g_action;
    int result = g_work_result;
    LeaveCriticalSection(&g_cs);

    if (cur_action == RA_IDLE && result != 0) {
        if (result == BANK_OK) {
            toast_success("Done! List refreshed.");
            text_input_clear(&g_ti_reason);
            refresh();
        } else {
            toast_error(bank_strerror(result));
        }

        EnterCriticalSection(&g_cs);
        g_work_result = 0;
        LeaveCriticalSection(&g_cs);
        return;
    }

    if (cur_action == RA_WORKING)
        return;

    if (g_loaded) {
        populate_table();
        g_loaded = 0;
    }

    if (cur_action == RA_CONFIRM_APPROVE) {
        ModalResult mr = modal_draw(&g_modal_approve);

        if (mr == MODAL_CONFIRM) {
            WorkArgs *wa = (WorkArgs *)malloc(sizeof(WorkArgs));
            if (!wa)
                return;

            wa->user_id = g_selected_user_id;
            wa->approve = 1;
            wa->reason[0] = '\0';

            EnterCriticalSection(&g_cs);
            g_action = RA_WORKING;
            LeaveCriticalSection(&g_cs);
            thread_pool_submit(g_thread_pool, do_registration_action, wa);
        } else if (mr == MODAL_CANCEL) {
            EnterCriticalSection(&g_cs);
            g_action = RA_IDLE;
            LeaveCriticalSection(&g_cs);
        }

        return;
    }

    if (cur_action == RA_CONFIRM_REJECT) {
        text_input_update(&g_ti_reason);
        ModalResult mr = modal_draw(&g_modal_reject);

        if (mr == MODAL_CONFIRM) {
            WorkArgs *wa = (WorkArgs *)malloc(sizeof(WorkArgs));
            if (!wa)
                return;
            
            wa->user_id = g_selected_user_id;
            wa->approve = 0;

            strncpy(wa->reason, g_ti_reason.buffer, 255);
            EnterCriticalSection(&g_cs);

            g_action = RA_WORKING;
            LeaveCriticalSection(&g_cs);
            thread_pool_submit(g_thread_pool, do_registration_action, wa);
        } else if (mr == MODAL_CANCEL) {
            EnterCriticalSection(&g_cs);
            g_action = RA_IDLE;
            LeaveCriticalSection(&g_cs);
        }

        return;
    }

    table_update(&g_table);
    int sel = table_get_selected(&g_table);
    g_btn_approve.is_disabled = g_btn_reject.is_disabled = (sel < 0);

    if (sel >= 0) {
        g_selected_user_id = g_pending[sel].user_id;

        if (button_draw(&g_btn_approve)) {
            char msg[200];
            snprintf(msg, sizeof(msg), "Approve '%s' and create their bank account?", g_pending[sel].username);
            modal_open(&g_modal_approve, "Approve Registration", msg, "Approve", "Cancel");
            
            EnterCriticalSection(&g_cs);
            g_action = RA_CONFIRM_APPROVE;
            LeaveCriticalSection(&g_cs);
        }

        if (button_draw(&g_btn_reject)) {
            char msg[200];
            snprintf(msg, sizeof(msg), "Reject '%s'? Enter a reason below (optional).", g_pending[sel].username);
            modal_open(&g_modal_reject, "Reject Registration", msg, "Reject", "Cancel");
            
            EnterCriticalSection(&g_cs);
            g_action = RA_CONFIRM_REJECT;
            LeaveCriticalSection(&g_cs);
        }
    }

    if (button_draw(&g_btn_back))
        gui_set_screen(SCREEN_ADMIN_DASHBOARD);
}

static void reg_draw(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    DrawTextEx(g_font_bold, "Registration Requests", (Vector2){ tx, 30 }, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);

    if (g_pending_count > 0) {
        char badge[32];
        snprintf(badge, sizeof(badge), "%d pending", g_pending_count);
        Vector2 bs = MeasureTextEx(g_font_bold, badge, THEME_FONT_SIZE_SM, 1);
        float bx = tx + MeasureTextEx(g_font_bold, "Registration Requests", THEME_FONT_SIZE_LG, 1).x + 16;
        DrawRectangleRounded((Rectangle){ bx, 32, bs.x + 18, bs.y + 8 }, 0.4f, 8, THEME_ERROR);
        DrawTextEx(g_font_bold, badge, (Vector2){ bx + 9, 36 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_PRIMARY);
    }

    DrawLine((int)tx, 68, sw - 20, 68, THEME_BORDER);

    if (g_loading) {
        DrawTextEx(g_font_regular, "Loading...", (Vector2){ tx, (float)sh * 0.5f }, THEME_FONT_SIZE_MD, 1, THEME_TEXT_SECONDARY);
    } else if (g_pending_count == 0) {
        DrawTextEx(g_font_regular, "No pending registration requests.", (Vector2){ tx, (float)sh * 0.5f - 20 }, THEME_FONT_SIZE_MD, 1, THEME_TEXT_SECONDARY);
    } else {
        table_draw(&g_table);
    }

    int sel = table_get_selected(&g_table);
    if (sel >= 0 && sel < g_pending_count) {
        float py = (float)sh - 148;
        DrawLine((int)tx, (int)py, sw - 20, (int)py, THEME_BORDER);
        DrawTextEx(g_font_bold, "Selected: ", (Vector2){ tx, py + 6 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);
        
        DrawTextEx(g_font_bold, g_pending[sel].username, (Vector2){ tx + 72, py + 6 }, THEME_FONT_SIZE_SM, 1, THEME_ACCENT);
        DrawTextEx(g_font_regular, g_pending[sel].email, (Vector2){ tx + 180, py + 6 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_PRIMARY);
        DrawTextEx(g_font_regular, g_pending[sel].full_name, (Vector2){ tx + 400, py + 6 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);
    }

    EnterCriticalSection(&g_cs);
    int working = (g_action == RA_WORKING);
    LeaveCriticalSection(&g_cs);

    if (working) {
        float cx = tx + 200, cy = (float)sh - 119;
        float angle = (float)GetTime() * 300.0f;
        DrawCircleSector((Vector2){ cx, cy }, 18, angle, angle + 270, 32, THEME_ACCENT);
        DrawTextEx(g_font_regular, "Processing...", (Vector2){ cx + 28, cy - 10 }, THEME_FONT_SIZE_MD, 1, THEME_TEXT_SECONDARY);
    } else {
        EnterCriticalSection(&g_cs);
        int show_reason = (g_action == RA_CONFIRM_REJECT || g_action == RA_IDLE);
        LeaveCriticalSection(&g_cs);

        if (show_reason && sel >= 0)
            text_input_draw(&g_ti_reason);
        
        if (sel >= 0 && !working) {
            button_draw(&g_btn_approve);
            button_draw(&g_btn_reject);
        }
    }

    button_draw(&g_btn_back);
}

ScreenCallbacks screen_admin_registrations_callbacks(void) {
    return (ScreenCallbacks){
        reg_init,
        reg_update,
        reg_draw,
        reg_unload
    };
}
