#include <math.h>
#include <raylib.h>

#include "gui/gui_core.h"
#include "gui/gui_theme.h"
#include "gui/screens/screen_splash.h"


#define SPLASH_DURATION 2.5f

static float g_timer = 0.0f;
static float g_alpha = 0.0f;

static void splash_init(void) {
    g_timer = 0;
    g_alpha = 0;
}

static void splash_unload(void) {}

static void splash_update(void) {
    g_timer += GetFrameTime();
    g_alpha = g_timer < 1.0f ? g_timer : 1.0f;

    if (g_timer >= SPLASH_DURATION)
        gui_set_screen(SCREEN_LOGIN);
}

static void splash_draw(void) {
    ClearBackground(THEME_BG_PRIMARY);

    int sw = GetScreenWidth(), sh = GetScreenHeight();
    unsigned char a = (unsigned char)(g_alpha * 255);

    const char *title = "NexBank";
    Vector2 ts = MeasureTextEx(g_font_bold, title, THEME_FONT_SIZE_XXL, 2);
    
    DrawTextEx(g_font_bold, title, (Vector2){(sw - ts.x) * 0.5f, (sh - ts.y) * 0.5f - 30}, THEME_FONT_SIZE_XXL, 2, (Color){212, 175, 55, a});

    const char *sub = "Secure Banking Platform";
    Vector2 ss = MeasureTextEx(g_font_regular, sub, THEME_FONT_SIZE_LG, 1);
    DrawTextEx(g_font_regular, sub, (Vector2){(sw - ss.x) * 0.5f, sh * 0.5f + 30}, THEME_FONT_SIZE_LG, 1, (Color){160, 165, 200, a});

    for (int i = 0; i < 6; i++) {
        float angle = g_timer * 1.5f + i * 1.047f;

        float r = 80.0f;
        float dot_x = sw * 0.5f + cosf(angle) * r;
        float dot_y = sh * 0.5f + sinf(angle) * r * 0.3f - 20;
        
        unsigned char da = (unsigned char)(sinf(angle + 1.57f) * 0.5f + 0.5f) * a / 255;
        DrawCircle((int)dot_x, (int)dot_y, 4, (Color){212, 175, 55, da});
    }

    float progress = g_timer / SPLASH_DURATION;

    int bar_w = 300, bar_h = 4;
    int bar_x = sw/2 - bar_w/2, bar_y = sh - 80;
    DrawRectangle(bar_x, bar_y, bar_w, bar_h, THEME_BORDER);
    DrawRectangle(bar_x, bar_y, (int)(bar_w * progress), bar_h, THEME_ACCENT);
}

ScreenCallbacks screen_splash_callbacks(void) {
    return (ScreenCallbacks){
        splash_init,
        splash_update,
        splash_draw,
        splash_unload
    };
}
