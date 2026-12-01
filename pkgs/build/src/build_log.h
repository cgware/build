#ifndef BUILD_LOG_H
#define BUILD_LOG_H

#include "platform.h"
#include "strv.h"

#include <stdio.h>

typedef struct build_log_s {
	char path[C_MAX_PATH];
	FILE *file;
} build_log_t;

typedef enum build_command_e {
	BUILD_CONFIGURE_CMAKE,
	BUILD_COMPILE_CMAKE,
	BUILD_COMPILE_MAKE,
} build_command_t;

int build_log_open(build_log_t *log, strv_t project, const char *backend);
int build_log_command(build_log_t *log, const char *const argv[], build_command_t command);
int build_log_close(build_log_t *log, int failed);

#endif
