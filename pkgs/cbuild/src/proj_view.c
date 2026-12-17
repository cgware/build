#include "proj_view.h"

#include "mem.h"
#include "proj_graph.h"
#include "vars.h"

#include <stdlib.h>

static strv_t package_name(const proj_t *proj, const target_t *target)
{
	return proj_get_str(proj, proj_get_pkg(proj, target->pkg)->strs + PKG_STR_NAME);
}

static int check_graph(const proj_t *proj, int allow_partial, dst_t errors)
{
	if (!proj->targets.cnt) {
		if (allow_partial && proj->missing.off.cnt) {
			return 0;
		}
		dputs(errors, STRV("No build targets found\n"));
		return 1;
	}

	arr_t order;
	alloc_t alloc = proj->pkgs.alloc;
	if (!arr_init(&order, 8, sizeof(uint), alloc)) {
		return 1;
	}

	int invalid = proj_graph_toposort_targets(proj, &order, alloc);
	if (!invalid) {
		arr_reset(&order, 0);
		invalid = proj_graph_toposort_packages(proj, &order, alloc);
	}

	arr_free(&order);
	return invalid;
}

size_t proj_print_missing(const proj_t *proj, dst_t dst)
{
	size_t off = dst.off;
	uint i	   = 0;
	strv_t missing;
	strbuf_foreach(&proj->missing, i, missing)
	{
		dst.off += dputf(dst, "Offline dependency unavailable: tmp/ext/%.*s\n", (int)missing.len, missing.data);
	}
	return dst.off - off;
}

int proj_validate(const proj_t *proj, dst_t errors)
{
	if (!proj) {
		return 1;
	}

	errors.off += proj_print_missing(proj, errors);
	if (check_graph(proj, 0, errors)) {
		return 1;
	}

	int invalid = proj->missing.off.cnt != 0;
	uint id	    = 0;
	const target_t *target;
	list_foreach_all(&proj->targets, id, target)
	{
		if (target->type <= TARGET_TYPE_UNKNOWN || target->type >= __TARGET_TYPE_MAX ||
		    (target->type == TARGET_TYPE_EXT && target->out_type == TARGET_TGT_TYPE_UNKNOWN)) {
			strv_t pkg  = package_name(proj, target);
			strv_t name = proj_get_str(proj, target->strs + TGT_STR_NAME);
			errors.off +=
				dputf(errors, "Missing output type for %.*s:%.*s\n", (int)pkg.len, pkg.data, (int)name.len, name.data);
			invalid = 1;
		}
	}

	return invalid;
}

static int compare_names(const void *a, const void *b)
{
	const target_view_t *l = *(target_view_t *const *)a;
	const target_view_t *r = *(target_view_t *const *)b;
	int cmp		       = strv_cmp(l->package, r->package);
	return cmp ? cmp : strv_cmp(l->name, r->name);
}

static int substitute(str_t *path, strv_t key, strv_t value)
{
	size_t offset = 0;
	const char *match;
	while ((match = strv_find(strv_skip(STRVS(*path), offset), key))) {
		size_t start = (size_t)(match - path->data);
		if (str_subreplace(path, start, start + key.len, value)) {
			return 1;
		}
		offset = start + value.len;
	}
	return 0;
}

static int output_path(const proj_view_t *view, const target_t *target, target_view_t *node, const vars_t *vars)
{
	const proj_t *proj = view->proj;
	str_t *out	   = &node->output;
#ifdef C_WIN
	const strv_t lib = STRV(".lib"), exe = STRV(".exe");
#else
	const strv_t lib = STRV(".a"), exe = STRV("");
#endif
	static const var_name_t dirs[] = {
		[TARGET_TYPE_EXE] = DIR_OUT_BIN,
		[TARGET_TYPE_LIB] = DIR_OUT_LIB,
		[TARGET_TYPE_EXT] = DIR_OUT_EXT,
		[TARGET_TYPE_TST] = DIR_OUT_TST,
	};

	if (target->type == TARGET_TYPE_DRV || target->type == TARGET_TYPE_UNKNOWN) {
		return 0;
	}

	*out			  = strz(128);
	strv_t name		  = node->package;
	strv_t values[__VARS_CNT] = {
		[ARCH]	   = view->arch,
		[CONFIG]   = view->config,
		[DIR_PROJ] = STRV(""),
		[DIR_OUT]  = proj_get_str(proj, proj->outdir),
	};

	strv_t dir = proj_get_str(proj, target->strs + TGT_STR_OUT);
	if (!dir.len) {
		dir = vars->vars[dirs[target->type]].val;
	}

	if (!out->data || !str_cat(out, dir) || vars_replace(vars, out, values)) {
		return 1;
	}

	if (out->len && out->data[out->len - 1] != '/' && !str_cat(out, STRV("/"))) {
		return 1;
	}

	if (target->type == TARGET_TYPE_EXT) {
		strv_t file = proj_get_str(proj, target->strs + TGT_STR_TGT);
		if (!file.len) {
			out->len = 0;
			return 0;
		}

		if (!str_cat(out, file) || vars_replace(vars, out, values)) {
			return 1;
		}

		return substitute(out, STRV("${EXT_LIB}"), lib) || substitute(out, STRV("${EXT_EXE}"), exe) ||
		       substitute(out, STRV("${TN}"), node->name) || substitute(out, STRV("${PN}"), name);
	}

	return substitute(out, STRV("${PN}"), name) || !str_cat(out, name) || !str_cat(out, target->type == TARGET_TYPE_LIB ? lib : exe);
}

static int init_target(proj_view_t *view, uint id, const target_t *target, const vars_t *vars, dst_t errors)
{
	static const char *types[] = {
		[TARGET_TYPE_UNKNOWN] = "unknown",
		[TARGET_TYPE_EXE]     = "executable",
		[TARGET_TYPE_LIB]     = "library",
		[TARGET_TYPE_DRV]     = "drivers",
		[TARGET_TYPE_EXT]     = "external",
		[TARGET_TYPE_TST]     = "test",
	};
	if ((uint)target->type >= __TARGET_TYPE_MAX) {
		return 1;
	}

	const proj_t *proj  = view->proj;
	target_view_t *node = &view->nodes[id];
	view->targets[id]   = node;
	node->package	    = package_name(proj, target);
	node->name	    = proj_get_str(proj, target->strs + TGT_STR_NAME);
	node->type	    = types[target->type];

	const pkg_t *pkg = proj_get_pkg(proj, target->pkg);
	strv_t base	 = proj_get_str(proj, pkg->strs + PKG_STR_SOURCE_DIR);
	if (!base.len) {
		base = proj_get_str(proj, pkg->strs + PKG_STR_PATH);
	}

	strv_t src = proj_get_str(proj, target->strs + TGT_STR_SRC);
	if (src.len && (base.len + src.len + 2 > sizeof(node->source.data) || !path_init_s(&node->source, base, '/') ||
			!path_push_s(&node->source, src, '/'))) {
		dputs(errors, STRV("Source path too long\n"));
		return 1;
	}

	if (target->has_unresolved) {
		if (!arr_init(&node->unresolved, 2, sizeof(strv_t), proj->pkgs.alloc)) {
			return 1;
		}
		list_node_t edge = target->unresolved;
		const uint *ref;
		list_foreach(&proj->lists, edge, ref)
		{
			strv_t name = proj_get_str(proj, *ref);
			if (arr_addv(&node->unresolved, &name, NULL)) {
				return 1;
			}
		}
	}

	return output_path(view, target, node, vars);
}

static void connect_targets(proj_view_t *view)
{
	const proj_t *proj    = view->proj;
	target_view_t **edges = view->targets + view->count;
	for (uint i = 0; i < view->count; i++) {
		const target_t *target = proj_get_target(proj, i);
		if (!target->has_deps) {
			continue;
		}
		target_view_t *node = &view->nodes[i];
		node->deps	    = edges;
		list_node_t edge    = target->deps;
		const uint *dep;
		list_foreach(&proj->deps, edge, dep)
		{
			view->nodes[*dep].dependent_count++;
			*edges++ = &view->nodes[*dep];
			node->dep_count++;
		}
		qsort(node->deps, node->dep_count, sizeof(*edges), compare_names);
	}

	qsort(view->targets, view->count, sizeof(*edges), compare_names);
	for (uint i = 0; i < view->count; i++) {
		target_view_t *node = view->targets[i];
		node->dependents    = edges;
		edges += node->dependent_count;
		node->dependent_count = 0;
	}

	for (uint i = 0; i < view->count; i++) {
		target_view_t *node = view->targets[i];
		for (uint j = 0; j < node->dep_count; j++) {
			target_view_t *dep = node->deps[j];
			if (!j || node->deps[j - 1] != dep) {
				dep->dependents[dep->dependent_count++] = node;
			}
		}
	}
}

void proj_view_free(proj_view_t *view)
{
	if (!view || !view->proj) {
		return;
	}

	if (view->nodes) {
		for (uint i = 0; i < view->count; i++) {
			arr_free(&view->nodes[i].unresolved);
			str_free(&view->nodes[i].output);
		}
	}

	size_t slots = view->count + 2 * (size_t)view->proj->deps.cnt;
	mem_free(view->targets, slots * sizeof(*view->targets));
	mem_free(view->nodes, view->count * sizeof(*view->nodes));
	*view = (proj_view_t){0};
}

int proj_view_options_valid(strv_t arch, strv_t config)
{
	strv_t invalid = STRV(" \t\r\n$");
	return arch.len && config.len && strv_cspan(arch, invalid) == arch.len && strv_cspan(config, invalid) == config.len;
}

int proj_view_init(proj_view_t *view, const proj_t *proj, strv_t arch, strv_t config, dst_t errors)
{
	if (!view) {
		return 1;
	}

	*view = (proj_view_t){0};
	if (!proj || !proj_view_options_valid(arch, config) || check_graph(proj, 1, errors)) {
		return 1;
	}

	*view = (proj_view_t){.proj = proj, .arch = arch, .config = config, .count = proj->targets.cnt};
	if (!view->count) {
		return 0;
	}

	size_t slots  = view->count + 2 * (size_t)proj->deps.cnt;
	view->nodes   = mem_calloc(view->count, sizeof(*view->nodes));
	view->targets = mem_calloc(slots, sizeof(*view->targets));
	if (!view->nodes || !view->targets) {
		proj_view_free(view);
		return 1;
	}

	vars_t vars;
	vars_init(&vars);
	uint id = 0;
	const target_t *target;
	list_foreach_all(&proj->targets, id, target)
	{
		if (init_target(view, id, target, &vars, errors)) {
			proj_view_free(view);
			return 1;
		}
	}
	connect_targets(view);
	return 0;
}

const target_view_t *proj_view_find(const proj_view_t *view, strv_t qualified_name)
{
	strv_t pkg, name;
	if (!view || strv_lsplit(qualified_name, ':', &pkg, &name) || !name.len) {
		return NULL;
	}

	for (uint i = 0; i < view->count; i++) {
		const target_view_t *node = view->targets[i];
		if (strv_eq(node->package, pkg) && strv_eq(node->name, name)) {
			return node;
		}
	}

	return NULL;
}

typedef struct visit_state_s {
	int shown;
	const target_view_t *parent;
	uint next;
} visit_state_t;

int proj_view_walk(const proj_view_t *view, proj_visit_fn visit, void *user)
{
	if (!view || !visit) {
		return 1;
	}

	if (!view->count) {
		return 0;
	}

	visit_state_t *states = mem_calloc(view->count, sizeof(*states));
	if (!states) {
		return 1;
	}

	for (uint i = 0; i < view->count; i++) {
		const target_view_t *node = view->targets[i];
		if (node->dependent_count) {
			continue;
		}

		uint depth = 0;
		while (node) {
			visit_state_t *state = &states[node - view->nodes];
			if (!state->shown) {
				state->shown = 1;
				visit(user, node, depth, 0);
			}

			if (state->next < node->dep_count) {
				const target_view_t *child = node->deps[state->next++];
				visit_state_t *child_state = &states[child - view->nodes];
				if (child_state->shown) {
					visit(user, child, depth + 1, 1);
				} else {
					child_state->parent = node;
					node		    = child;
					depth++;
				}
			} else {
				node = state->parent;
				if (node) {
					depth--;
				}
			}
		}
	}
	mem_free(states, view->count * sizeof(*states));
	return 0;
}
