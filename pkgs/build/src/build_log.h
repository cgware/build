#ifndef BUILD_LOG_H
#define BUILD_LOG_H

#include "ctime.h"
#include "dst.h"
#include "platform.h"

#include <stdio.h>

typedef struct build_log_s {
	char path[C_MAX_PATH + CTIME_BUF_SIZE + 1];
	FILE *file;
} build_log_t;

typedef enum build_command_e {
	BUILD_CONFIGURE_CMAKE,
	BUILD_COMPILE_CMAKE,
	BUILD_COMPILE_MAKE,
} build_command_t;

int build_log_prefix(char *prefix, size_t size, strv_t project);
int build_log_open(build_log_t *log, const char *prefix, const char *name);
dst_t build_log_dst(const build_log_t *log);
int build_log_command(build_log_t *log, const char *const argv[], build_command_t command);
int build_log_close(build_log_t *log, int failed);

#endif
