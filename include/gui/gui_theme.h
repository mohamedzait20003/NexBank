#pragma once
#include <raylib.h>

/* ---- Surfaces ---- */
#define THEME_BG_PRIMARY      (Color){247, 248, 250, 255}
#define THEME_BG_SECONDARY    (Color){238, 241, 245, 255}
#define THEME_BG_CARD         (Color){255, 255, 255, 255}
#define THEME_BG_INPUT        (Color){255, 255, 255, 255}
#define THEME_BG_SIDEBAR      (Color){255, 255, 255, 255}

/* ---- Accent (indigo) ---- */
#define THEME_ACCENT          (Color){79,  70,  229, 255}
#define THEME_ACCENT_DIM      (Color){67,  56,  202, 255}
#define THEME_ACCENT_SOFT     (Color){238, 240, 255, 255} 
#define THEME_ACCENT_BLUE     (Color){14,  165, 233, 255}

/* ---- Text ---- */
#define THEME_TEXT_PRIMARY    (Color){30,  41,  59,  255}
#define THEME_TEXT_SECONDARY  (Color){100, 116, 139, 255}
#define THEME_TEXT_MUTED      (Color){148, 163, 184, 255}
#define THEME_TEXT_ON_ACCENT  (Color){255, 255, 255, 255}

/* ---- Status ---- */
#define THEME_SUCCESS         (Color){22,  163, 74,  255}
#define THEME_ERROR           (Color){220, 38,  38,  255}
#define THEME_WARNING         (Color){217, 119, 6,   255}

/* ---- Lines & effects ---- */
#define THEME_BORDER          (Color){226, 232, 240, 255}
#define THEME_HOVER_OVERLAY   (Color){15,  23,  42,  12} 
#define THEME_SHADOW          (Color){15,  23,  42,  22} 

/* ---- Sizes ---- */
#define THEME_FONT_SIZE_SM   16
#define THEME_FONT_SIZE_MD   20
#define THEME_FONT_SIZE_LG   26
#define THEME_FONT_SIZE_XL   36
#define THEME_FONT_SIZE_XXL  48
#define THEME_CORNER_RADIUS  10.0f
#define THEME_SIDEBAR_WIDTH  220

extern Font g_font_regular;
extern Font g_font_bold;

void theme_load_fonts(void);
void theme_unload_fonts(void);
