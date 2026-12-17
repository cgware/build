#ifndef BUILD_INSPECT_H
#define BUILD_INSPECT_H

#include "proj.h"

typedef enum inspect_command_e {
	INSPECT_PROJECT,
	INSPECT_TARGETS,
	INSPECT_DEPS,
	INSPECT_EXPLAIN,
	INSPECT_VALIDATE,
	INSPECT_DOCTOR,
} inspect_command_t;

typedef struct inspection_s {
	inspect_command_t command;
	strv_t project;
	strv_t arch;
	strv_t config;
	strv_t target;
	int json;
	int tree;
} inspection_t;

void inspect_usage(void);
int inspect_parse(inspection_t *options, int argc, const char **argv);
int inspect_project(const inspection_t *options, const proj_t *proj);

#endif
