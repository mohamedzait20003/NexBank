#pragma once
#include <stdbool.h>

/* Show the native "Save As" dialog. On confirm, writes the chosen full path
   into out_path and returns true; returns false if the user cancels. */
bool save_file_dialog(char *out_path, int out_size, const char *default_name);
