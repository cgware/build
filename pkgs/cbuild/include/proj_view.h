#ifndef PROJ_VIEW_H
#define PROJ_VIEW_H

#include "path.h"
#include "proj.h"

typedef struct target_view_s target_view_t;

struct target_view_s {
	strv_t package;
	strv_t name;
	const char *type;
	path_t source;
	str_t output;
	target_view_t **deps;
	uint dep_count;
	target_view_t **dependents;
	uint dependent_count;
	arr_t unresolved;
};

typedef struct proj_view_s {
	const proj_t *proj;
	strv_t arch;
	strv_t config;
	target_view_t **targets;
	uint count;
	target_view_t *nodes;
} proj_view_t;

typedef void (*proj_visit_fn)(void *user, const target_view_t *target, uint depth, int repeated);

size_t proj_print_missing(const proj_t *proj, dst_t dst);

int proj_validate(const proj_t *proj, dst_t errors);
int proj_view_options_valid(strv_t arch, strv_t config);
int proj_view_init(proj_view_t *view, const proj_t *proj, strv_t arch, strv_t config, dst_t errors);
void proj_view_free(proj_view_t *view);
const target_view_t *proj_view_find(const proj_view_t *view, strv_t qualified_name);

int proj_view_walk(const proj_view_t *view, proj_visit_fn visit, void *user);
int proj_view_json(const proj_view_t *view, dst_t dst);

#endif
