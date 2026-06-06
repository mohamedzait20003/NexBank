/* The Win32 common-dialog API (GetSaveFileName) lives in wingdi/winuser/commdlg,
   which the project globally strips out (NOGDI/NOUSER/WIN32_LEAN_AND_MEAN) to
   avoid clashing with raylib. This translation unit deliberately undoes that and
   does NOT include raylib, so it gets the full Win32 headers without conflict. */
#undef WIN32_LEAN_AND_MEAN
#undef NOGDI
#undef NOUSER

#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <commdlg.h>

#include "utils/file_dialog.h"

/* Declared here (instead of including raylib.h) so this file can use the full
   Win32 headers. Resolves to raylib's GetWindowHandle at link time. */
extern void *GetWindowHandle(void);

bool save_file_dialog(char *out_path, int out_size, const char *default_name) {
    char filename[MAX_PATH] = {0};
    snprintf(filename, sizeof(filename), "%s", default_name ? default_name : "export.csv");

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = (HWND)GetWindowHandle();
    ofn.lpstrFilter = "CSV files (*.csv)\0*.csv\0All files (*.*)\0*.*\0";
    ofn.lpstrFile   = filename;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = "csv";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetSaveFileNameA(&ofn)) {
        snprintf(out_path, out_size, "%s", filename);
        return true;
    }

    return false;
}
