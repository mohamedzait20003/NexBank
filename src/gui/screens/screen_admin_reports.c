#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>

#include "db/db_pool.h"
#include "db/db_report.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "gui/widgets/card.h"
#include "gui/widgets/toast.h"
#include "ipc/shared_memory.h"
#include "gui/widgets/button.h"
#include "utils/file_dialog.h"
#include "threading/thread_pool.h"
#include "gui/screens/screen_admin_reports.h"


extern ThreadPool *g_thread_pool;

static BankReport g_report;
static Button g_btn_generate, g_btn_export, g_btn_back;

static int g_loaded = 0;

static void export_report_csv(void) {
    if (!g_loaded) {
        toast_warning("Generate a report first");
        return;
    }

    char path[512];
    if (!save_file_dialog(path, sizeof(path), "bank_report.csv"))
        return;   /* user cancelled */

    FILE *f = fopen(path, "w");
    if (!f) {
        toast_error("Could not write to that location");
        return;
    }

    fprintf(f, "Metric,Value\n");
    fprintf(f, "Total Deposits (24h),%.2f\n", g_report.total_deposits);
    fprintf(f, "Total Withdrawals (24h),%.2f\n", g_report.total_withdrawals);
    fprintf(f, "Active Loans,%.2f\n", g_report.total_active_loans);
    fprintf(f, "Investments,%.2f\n", g_report.total_investments);
    fprintf(f, "Customers,%d\n", g_report.user_count);
    fprintf(f, "Open Tickets,%d\n", g_report.open_tickets);
    fclose(f);

    toast_success("Report exported");
}

static void generate_report(void *arg) {
    (void)arg;
    MYSQL *conn = db_pool_acquire();

    if (!conn)
        return;
    
    time_t now = time(NULL), from = now - 86400;
    db_report_generate(conn, from, now, &g_report);
    db_pool_release(conn); g_loaded = 1;
}

static void admin_reports_init(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float tx = THEME_SIDEBAR_WIDTH + 20;

    g_btn_generate = button_make_primary(tx, 80, 180, 44, "Generate Report");
    g_btn_export   = button_make(tx + 196, 80, 150, 44, "Export CSV");
    g_btn_back = button_make_back(GetScreenWidth());
    memset(&g_report, 0, sizeof(g_report)); g_loaded = 0;
    thread_pool_submit(g_thread_pool, generate_report, NULL);
}

static void admin_reports_unload(void) {}

static void admin_reports_update(void) {
    g_btn_back = button_make_back(GetScreenWidth());

    if (button_draw(&g_btn_generate)) {
        g_loaded = 0;
        thread_pool_submit(g_thread_pool, generate_report, NULL);
        toast_info("Generating report...");
    }

    if (button_draw(&g_btn_export))
        export_report_csv();

    if (button_draw(&g_btn_back)) gui_set_screen(SCREEN_ADMIN_DASHBOARD);
}

static void admin_reports_draw(void) {
    float tx = THEME_SIDEBAR_WIDTH + 20;
    DrawTextEx(g_font_bold, "Bank Reports", (Vector2){tx,30}, THEME_FONT_SIZE_LG, 1, THEME_ACCENT);
    DrawLine((int)tx, 65, GetScreenWidth()-20, 65, THEME_BORDER);

    button_draw(&g_btn_generate);
    button_draw(&g_btn_export);
    button_draw(&g_btn_back);

    if (g_loaded) {
        float cy = 150, cw = 230, ch = 110, gap = 24;
        char dep[64], wid[64], loans[64], inv[64], users[32], tickets[32];

        snprintf(dep, 64, "%.2f", g_report.total_deposits);
        snprintf(wid, 64, "%.2f", g_report.total_withdrawals);
        snprintf(loans, 64, "%.2f", g_report.total_active_loans);
        snprintf(inv, 64, "%.2f", g_report.total_investments);
        snprintf(users, 32, "%d", g_report.user_count);
        snprintf(tickets,32, "%d", g_report.open_tickets);

        Card cards[] = {
            {{tx, cy, cw, ch}, "Total Deposits", dep, "Last 24h", THEME_SUCCESS},
            {{tx+cw+gap, cy, cw, ch}, "Total Withdrawals", wid, "Last 24h", THEME_WARNING},
            {{tx+(cw+gap)*2, cy, cw, ch}, "Active Loans", loans, "Total", THEME_ACCENT_BLUE},
            {{tx+(cw+gap)*3, cy, cw, ch}, "Investments", inv, "Active", THEME_ACCENT},
            {{tx, cy+ch+gap, cw, ch}, "Customers", users, "Total", THEME_SUCCESS},
            {{tx+cw+gap, cy+ch+gap, cw, ch}, "Open Tickets", tickets,"Pending",  THEME_ERROR},
        };

        for (int i = 0; i < 6; i++)
            card_draw(&cards[i]);

        char ts[64];
        snprintf(ts, 64, "Generated: %s", g_report.generated_at ? ctime(&g_report.generated_at) : "N/A");
        DrawTextEx(g_font_regular, ts, (Vector2){tx, cy+2*(ch+gap)+20}, THEME_FONT_SIZE_SM, 1, THEME_TEXT_MUTED);
    } else {
        DrawTextEx(g_font_regular, "Loading...", (Vector2){tx, 200}, THEME_FONT_SIZE_MD, 1, THEME_TEXT_SECONDARY);
    }
}

ScreenCallbacks screen_admin_reports_callbacks(void) {
    return (ScreenCallbacks){
        admin_reports_init,
        admin_reports_update,
        admin_reports_draw,
        admin_reports_unload
    };
}
