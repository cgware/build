#ifndef PROJ_LOAD_H
#define PROJ_LOAD_H

#include "config_fs.h"
#include "proj.h"

int proj_load(proj_t *proj, fs_t *fs, strv_t dir, config_fs_mode_t mode, alloc_t alloc, dst_t report, dst_t errors);

#endif
