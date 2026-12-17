#ifndef CBUILD_H
#define CBUILD_H

#include "gen.h"
#include "proj_load.h"

typedef struct cbuild_options_s {
	strv_t project;
	strv_t build_dir;
	strv_t generator_dir;
	strv_t cmake_generator;
	strv_t arch;
	strv_t config;
	strv_t targets;
	int open;
	int develop;
	int compile_only;
} cbuild_options_t;

typedef enum build_command_e {
	BUILD_CONFIGURE_CMAKE,
	BUILD_COMPILE_CMAKE,
	BUILD_COMPILE_MAKE,
} build_command_t;

// argv is valid for this call only. Return nonzero to stop the build.
typedef int (*cbuild_run_fn)(void *user, const char *const argv[], build_command_t command);
typedef void (*cbuild_tool_fn)(void *user, const char *name, int available);

cbuild_options_t cbuild_defaults(void);
strv_t cbuild_default_generator(void);
int cbuild_generate(const cbuild_options_t *options, const gen_driver_t *driver, fs_t *fs, dst_t report, dst_t errors);
int cbuild_compile(const cbuild_options_t *options, const gen_driver_t *driver, cbuild_run_fn run, void *user);
int cbuild_check_tools(cbuild_tool_fn report, void *user);

#endif
