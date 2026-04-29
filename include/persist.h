#pragma once
#include "types.h"

/* Custom component persistence */
int  comp_save(const CompType *ct, const char *dir);
int  comp_load_all(App *a, const char *dir);
int  comp_load_file(App *a, const char *path);
int  creator_build_comptype(App *a, CompType *out);

/* Main flow persistence */
int  flow_save(App *a, const char *path);
int  flow_load(App *a, const char *path);
int  flow_scan(const char *dir,
               char paths[][FLOW_PATH_LEN],
               char names[][64], int max);
