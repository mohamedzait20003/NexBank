#include <stddef.h>

#include "utils/logger.h"
#include "gui/gui_theme.h"

Font g_font_bold;
Font g_font_regular;


void theme_load_fonts(void) {
    g_font_regular = LoadFontEx("assets/fonts/Roboto-Regular.ttf", 32, NULL, 0);
    g_font_bold = LoadFontEx("assets/fonts/Roboto-Regular.ttf", 32, NULL, 0);

    if (g_font_regular.texture.id == 0) {
        LOG_WARN("Roboto-Regular.ttf not found, using default font");
        g_font_regular = GetFontDefault();
    }

    if (g_font_bold.texture.id == 0) {
        LOG_WARN("Roboto-Regular.ttf not found, using default font");
        g_font_bold = GetFontDefault();
    }

    SetTextureFilter(g_font_regular.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(g_font_bold.texture, TEXTURE_FILTER_BILINEAR);
}

void theme_unload_fonts(void) {
    if (g_font_regular.texture.id != GetFontDefault().texture.id)
        UnloadFont(g_font_regular);
        
    if (g_font_bold.texture.id != GetFontDefault().texture.id)
        UnloadFont(g_font_bold);
}
