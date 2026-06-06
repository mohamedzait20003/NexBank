#include <stdlib.h>
#include <string.h>
#include <raylib.h>
#include <windows.h>

#include "auth/auth.h"
#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "ipc/shared_memory.h"
#include "utils/error_codes.h"
#include "gui/widgets/toast.h"
#include "gui/widgets/button.h"
#include "threading/thread_pool.h"
#include "gui/widgets/text_input.h"
#include "gui/screens/screen_login.h"
#include "gui/screens/screen_register.h"


extern ThreadPool *g_thread_pool;

static Button g_btn_login;
static Button g_btn_register;
static TextInput g_ti_username;
static TextInput g_ti_password;

typedef enum { 
    LS_IDLE,
    LS_PENDING,
    LS_DONE
} LoginState;

typedef struct {
    char username[65];
    char password[65];
} LoginArgs;


static volatile int g_result  = 0;
static volatile LoginState g_state = LS_IDLE;

static CRITICAL_SECTION g_cs;
static AuthResult g_auth_result;


static void do_login_work(void *arg) {
    LoginArgs *la = (LoginArgs *)arg;
    AuthResult result;

    int rc = auth_login(la->username, la->password, "127.0.0.1", &result);
    EnterCriticalSection(&g_cs);
    
    g_auth_result = result;
    g_result = rc;
    g_state = LS_DONE;

    LeaveCriticalSection(&g_cs);
    free(la);
}

static Rectangle g_card;

static void login_layout(void) {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float cx = sw * 0.5f, cy = sh * 0.5f, fw = 360.0f;

    g_card = (Rectangle){ cx - 220, cy - 168, 440, 376 };
    g_ti_username.bounds  = (Rectangle){ cx - fw*0.5f, cy - 18,  fw, 46 };
    g_ti_password.bounds  = (Rectangle){ cx - fw*0.5f, cy + 42,  fw, 46 };
    g_btn_login.bounds    = (Rectangle){ cx - fw*0.5f, cy + 106, fw, 46 };
    g_btn_register.bounds = (Rectangle){ cx - fw*0.5f, cy + 162, fw, 38 };
}

static void login_init(void) {
    text_input_init(&g_ti_username, 0, 0, 0, 0, "Username", false);
    text_input_init(&g_ti_password, 0, 0, 0, 0, "Password", true);

    g_btn_login = button_make_primary(0, 0, 0, 0, "Sign In");
    g_btn_register = button_make(0, 0, 0, 0, "Create Account");
    login_layout();
    text_input_focus(&g_ti_username);
   
    g_state = LS_IDLE;
    InitializeCriticalSection(&g_cs);
}

static void login_unload(void) {
    DeleteCriticalSection(&g_cs);
}

static void login_update(void) {
    login_layout();
    text_input_update(&g_ti_username);
    text_input_update(&g_ti_password);

    if (g_state == LS_DONE) {
        EnterCriticalSection(&g_cs);

        int rc = g_result;
        AuthResult ar = g_auth_result;

        g_state = LS_IDLE;
        LeaveCriticalSection(&g_cs);

        if (rc == BANK_OK) {
            shm_set_session(ar.user.user_id, ar.user.username, ar.user.role == ROLE_ADMIN ? "admin" : "user", ar.session.token);
            toast_success("Welcome back!");
            gui_set_screen(ar.user.role == ROLE_ADMIN ? SCREEN_ADMIN_DASHBOARD : SCREEN_USER_DASHBOARD);
        } else if (rc == BANK_ERR_PENDING_APPROVAL) {
            toast_warning(ar.error[0] ? ar.error : "Your account is pending admin approval");
        } else {
            toast_error(ar.error[0] ? ar.error : bank_strerror(rc));
        }

        return;
    }

    if (g_state == LS_IDLE) {
        if (IsKeyPressed(KEY_ENTER) || button_draw(&g_btn_login)) {
            if (strlen(g_ti_username.buffer) == 0) {
                g_ti_username.error_msg = "Username is required";
                return;
            }

            g_ti_username.error_msg = NULL;
            g_ti_password.error_msg = NULL;

            LoginArgs *la = (LoginArgs *)malloc(sizeof(LoginArgs));
            
            if (!la)
                return;
            
            strncpy(la->username, g_ti_username.buffer, 64);
            strncpy(la->password, g_ti_password.buffer, 64);

            g_state = LS_PENDING;
            thread_pool_submit(g_thread_pool, do_login_work, la);
        }
        if (button_draw(&g_btn_register))
            gui_set_screen(SCREEN_REGISTER);
    }
}

static void draw_centered(Font font, const char *text, float cx, float y, int size, float spacing, Color color) {
    Vector2 sz = MeasureTextEx(font, text, (float)size, spacing);
    DrawTextEx(font, text, (Vector2){cx - sz.x * 0.5f, y}, (float)size, spacing, color);
}

static void login_draw(void) {
    Rectangle card = g_card;
    float cx = card.x + card.width * 0.5f;

    DrawRectangleRounded((Rectangle){card.x + 2, card.y + 8, card.width, card.height}, 0.05f, 8, THEME_SHADOW);
    DrawRectangleRounded(card, 0.05f, 8, THEME_BG_CARD);
    DrawRectangleRoundedLines(card, 0.05f, 8, THEME_BORDER);

    /* Brand mark */
    DrawRectangleRounded((Rectangle){cx - 22, card.y + 28, 44, 44}, 0.3f, 8, THEME_ACCENT);
    draw_centered(g_font_bold, "N", cx, card.y + 36, THEME_FONT_SIZE_LG, 1, THEME_TEXT_ON_ACCENT);

    draw_centered(g_font_bold, "Welcome back", cx, card.y + 88, THEME_FONT_SIZE_LG, 1, THEME_TEXT_PRIMARY);
    draw_centered(g_font_regular, "Sign in to your NexBank account", cx, card.y + 120, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);

    text_input_draw(&g_ti_username);
    text_input_draw(&g_ti_password);

    if (g_state != LS_PENDING) {
        button_draw(&g_btn_login);
        button_draw(&g_btn_register);
    } else {
        float angle = (float)GetTime() * 300.0f;
        DrawCircleSector((Vector2){cx, card.y + 248}, 18, angle, angle + 270, 32, THEME_ACCENT);
        draw_centered(g_font_regular, "Signing in...", cx, card.y + 276, THEME_FONT_SIZE_SM, 1, THEME_TEXT_SECONDARY);
    }
}

ScreenCallbacks screen_login_callbacks(void) {
    return (ScreenCallbacks){ login_init, login_update, login_draw, login_unload };
}
