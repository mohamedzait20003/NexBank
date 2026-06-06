#include <stdlib.h>
#include <string.h>
#include <raylib.h>
#include <windows.h>

#include "auth/auth.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "gui/widgets/toast.h"
#include "gui/widgets/button.h"
#include "utils/error_codes.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "gui/screens/screen_register.h"

extern ThreadPool *g_thread_pool;

static Rectangle g_card;
static TextInput g_ti[5];
static Button g_btn_register, g_btn_back;

typedef enum {
    RS_IDLE,
    RS_PENDING,
    RS_DONE
} RegState;


static volatile int g_result = 0;
static volatile RegState g_state  = RS_IDLE;

static char g_error[256];
static CRITICAL_SECTION  g_cs;

typedef struct {
    char username[65];
    char email[256];
    char full_name[256];
    char phone[33];
    char password[65];
} RegArgs;

static void do_register_work(void *arg) {
    RegArgs *ra = (RegArgs *)arg;
    AuthResult ar;

    int rc = auth_register(ra->username, ra->email, ra->password, ra->full_name, ra->phone, &ar);

    EnterCriticalSection(&g_cs);
    g_result = rc;
    if (rc != BANK_OK)
        strncpy(g_error, ar.error[0] ? ar.error : bank_strerror(rc), 255);
    g_state = RS_DONE;
    LeaveCriticalSection(&g_cs);

    free(ra);
}

static void register_layout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float cx = sw * 0.5f, fw = 360.0f;
    float top = sh * 0.5f - 290;
    float start = top + 96;

    g_card = (Rectangle){ cx - 220, top, 440, 568 };

    for (int i = 0; i < 5; i++)
        g_ti[i].bounds = (Rectangle){ cx - fw*0.5f, start + i*58, fw, 46 };

    g_btn_register.bounds = (Rectangle){ cx - fw*0.5f, start + 5*58 + 14, fw, 46 };
    g_btn_back.bounds = (Rectangle){ cx - fw*0.5f, start + 5*58 + 72, fw, 38 };
}

static void register_init(void) {
    const char *placeholders[] = {
        "Username",
        "Email",
        "Full Name",
        "Phone",
        "Password"
    };

    bool is_pwd[] = {
        false,
        false,
        false,
        false,
        true
    };

    for (int i = 0; i < 5; i++)
        text_input_init(&g_ti[i], 0, 0, 0, 0, placeholders[i], is_pwd[i]);

    g_btn_register = button_make_primary(0, 0, 0, 0, "Create Account");
    g_btn_back = button_make(0, 0, 0, 0, "Back to Sign In");

    register_layout();
    text_input_focus(&g_ti[0]);

    g_state = RS_IDLE;
    InitializeCriticalSection(&g_cs);
}

static void register_unload(void) {
    DeleteCriticalSection(&g_cs);
}

static void register_update(void) {
    register_layout();

    for (int i = 0; i < 5; i++)
        text_input_update(&g_ti[i]);

    if (g_state == RS_DONE) {
        EnterCriticalSection(&g_cs);
        int rc = g_result;
        char err[256];

        strncpy(err, g_error, 255);
        g_state = RS_IDLE;
        LeaveCriticalSection(&g_cs);

        if (rc == BANK_OK) {
            toast_success("Request submitted! An admin will review your account.");
            gui_set_screen(SCREEN_LOGIN);
        } else {
            toast_error(err);
        }

        return;
    }

    if (g_state == RS_IDLE) {
        if (button_draw(&g_btn_register)) {
            RegArgs *ra = (RegArgs *)malloc(sizeof(RegArgs));
            if (!ra)
                return;

            strncpy(ra->username, g_ti[0].buffer, 64);
            strncpy(ra->email, g_ti[1].buffer, 255);
            strncpy(ra->full_name, g_ti[2].buffer, 255);
            strncpy(ra->phone, g_ti[3].buffer, 32);
            strncpy(ra->password, g_ti[4].buffer, 64);

            g_state = RS_PENDING;
            thread_pool_submit(g_thread_pool, do_register_work, ra);
        }

        if (button_draw(&g_btn_back))
            gui_set_screen(SCREEN_LOGIN);
    }
}

static void register_draw(void) {
    Rectangle card = g_card;
    float cx = card.x + card.width * 0.5f;

    DrawRectangleRounded((Rectangle){ card.x + 2, card.y + 8, card.width, card.height }, 0.04f, 8, THEME_SHADOW);
    DrawRectangleRounded(card, 0.04f, 8, THEME_BG_CARD);
    DrawRectangleRoundedLines(card, 0.04f, 8, THEME_BORDER);

    Vector2 ts = MeasureTextEx(g_font_bold, "Create Account", THEME_FONT_SIZE_LG, 1);
    DrawTextEx(g_font_bold, "Create Account", (Vector2){ cx - ts.x*0.5f, card.y + 30 }, THEME_FONT_SIZE_LG, 1, THEME_TEXT_PRIMARY);

    Vector2 ss = MeasureTextEx(g_font_regular, "Register — an admin will review your account", THEME_FONT_SIZE_SM, 1);
    DrawTextEx(g_font_regular, "Register — an admin will review your account", (Vector2){ cx - ss.x*0.5f, card.y + 62 }, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);

    for (int i = 0; i < 5; i++)
        text_input_draw(&g_ti[i]);

    if (g_state != RS_PENDING) {
        button_draw(&g_btn_register);
        button_draw(&g_btn_back);
    } else {
        float angle = (float)GetTime() * 300.0f;
        DrawCircleSector((Vector2){ cx, card.y + card.height - 70 }, 18, angle, angle + 270, 32, THEME_ACCENT);
    }
}

ScreenCallbacks screen_register_callbacks(void) {
    return (ScreenCallbacks){
        register_init,
        register_update,
        register_draw,
        register_unload
    };
}
