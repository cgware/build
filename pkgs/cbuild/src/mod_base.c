#include "mod_base.h"

#include "cfs.h"
#include "log.h"
#include "path.h"

static int add_dependency(proj_t *proj, const pkg_t *pkg, uint id, uint dep, strv_t unresolved)
{
	if (!pkg) {
		return unresolved.data ? proj_add_unresolved(proj, id, unresolved) : proj_add_dep(proj, id, dep);
	}
	if (pkg->has_targets) {
		const target_t *t;
		id = pkg->targets;
		list_foreach(&proj->targets, id, t)
		{
			if (unresolved.data ? proj_add_unresolved(proj, id, unresolved) : proj_add_dep(proj, id, dep)) {
				return 1;
			}
		}
	}
	return 0;
}

static int apply_dep(proj_t *proj, const pkg_t *owner, uint id, strv_t ref, int incomplete)
{
	strv_t name, target;
	strv_lsplit(ref, ':', &name, &target);
	uint pkg_id;
	const pkg_t *pkg = proj_find_pkg(proj, name, &pkg_id);
	if (!pkg) {
		if (incomplete) {
			return add_dependency(proj, owner, id, 0, ref);
		}
		log_error("cbuild.config", "package not found: %.*s", (int)name.len, name.data);
		return 1;
	}

	list_node_t dep;
	if (target.len) {
		if (!proj_find_target(proj, pkg_id, target, &dep)) {
			log_error("cbuild.config", "target not found: %.*s", (int)ref.len, ref.data);
			return 1;
		}
		return add_dependency(proj, owner, id, dep, STRV_NULL);
	}

	if (pkg->has_targets) {
		const target_t *t;
		dep = pkg->targets;
		list_foreach(&proj->targets, dep, t)
		{
			if (t->type != TARGET_TYPE_TST && add_dependency(proj, owner, id, dep, STRV_NULL)) {
				return 1;
			}
		}
	}
	return 0;
}

static int mod_base_apply_val(mod_t *mod, const config_schema_t *schema, const config_t *config, const config_val_t *v, proj_t *proj)

{
	config_schema_op_t *op = config_schema_get_op(schema, v->op);
	if (op == NULL) {
		log_error("cbuild", "config", NULL, "invalid op: %d", v->op);
		return 1;
	}

	pkg_t *pkg    = NULL;
	target_t *tgt = NULL;

	switch (op->scope) {
	case CONFIG_SCOPE_PKG: {
		pkg = proj_get_pkg(proj, v->pkg);
		if (pkg == NULL) {
			log_error("cbuild", "proj_cfg", NULL, "package does not exist: %d", v->pkg);
			return 1;
		}
		break;
	}
	case CONFIG_SCOPE_TGT: {
		tgt = proj_get_target(proj, v->tgt);
		if (tgt == NULL) {
			log_error("cbuild", "proj_cfg", NULL, "target does not exist: %d", v->tgt);
			return 1;
		}
		break;
	}
	default: {
		log_error("cbuild", "mod_cfg", NULL, "invalid op scope: %d", op->scope);
		return 1;
	}
	}

	switch (v->op - mod->ops) {
	case CONFIG_PKG_PATH: {
		strv_t val = strvbuf_get(&config->strs, v->args.s);
		if (cfs_path_root_len(val)) {
			path_t dir;
			path_init(&dir, STRV("local"));
			if (!path_push(&dir, proj_get_str(proj, pkg->strs + PKG_STR_NAME))) {
				return 1;
			}
			return proj_set_str(proj, pkg->strs + PKG_STR_SOURCE_DIR, val) ||
			       proj_set_str(proj, pkg->strs + PKG_STR_PATH, STRVS(dir));
		}
		return proj_set_str(proj, pkg->strs + PKG_STR_PATH, val);
	}
	case CONFIG_PKG_DEPS:
	case CONFIG_TGT_DEPS: {
		const size_t *str;
		list_node_t it = v->args.l;
		list_foreach(&config->lists, it, str)
		{
			strv_t ref = strvbuf_get(&config->strs, *str);
			if (apply_dep(proj, pkg, v->tgt, ref, config->missing.off.cnt)) {
				return 1;
			}
		}
		break;
	}
	case CONFIG_TGT_SRC: {
		strv_t val = strvbuf_get(&config->strs, v->args.s);
		proj_set_str(proj, tgt->strs + TGT_STR_SRC, val);
		break;
	}
	case CONFIG_TGT_INC: {
		strv_t val = strvbuf_get(&config->strs, v->args.s);
		proj_set_str(proj, tgt->strs + TGT_STR_INC, val);
		break;
	}
	case CONFIG_TGT_INCS_PRIV: {
		const size_t *str;
		list_node_t it = v->args.l;
		list_foreach(&config->lists, it, str)
		{
			strv_t val = strvbuf_get(&config->strs, *str);
			if (proj_add_inc_priv(proj, v->tgt, val)) {
				return 1;
			}
		}
		break;
	}
	}

	return 0;
}

static int s_mod_base_init(mod_t *mod, uint cap, config_schema_t *config_schema, alloc_t alloc)
{
	(void)cap;
	(void)alloc;

	uint first = config_schema->ops.cnt;

	config_schema_op_desc_t ops[] = {
		{.name = STRV("pkgs"), .scope = CONFIG_SCOPE_GLOBAL, .type = CONFIG_TYPE_STR_LIST, .priv = mod},
		{.name = STRV("path"), .scope = CONFIG_SCOPE_PKG, .type = CONFIG_TYPE_STR, .priv = mod},
		{.name = STRV("deps"), .scope = CONFIG_SCOPE_PKG, .type = CONFIG_TYPE_STR_LIST, .priv = mod},
		{.name = STRV("tgts"), .scope = CONFIG_SCOPE_PKG, .type = CONFIG_TYPE_STR_LIST, .priv = mod},
		{.name = STRV("type"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_INT, .priv = mod},
		{.name = STRV("src"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_STR, .priv = mod},
		{.name = STRV("inc"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_STR, .priv = mod},
		{.name = STRV("incs_priv"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_STR_LIST, .priv = mod},
		{.name = STRV("deps"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_STR_LIST, .priv = mod},

	};

	if (config_schema_add_ops(config_schema, ops, sizeof(ops))) {
		return 1;
	}

	mod->ops = first;

	return 0;
}

static mod_t mod_base = {
	.name	   = STRVT("mod_base"),
	.init	   = s_mod_base_init,
	.apply_val = mod_base_apply_val,
};

int mod_base_init(uint cap, config_schema_t *config_schema, alloc_t alloc)
{
	return mod_base.init(&mod_base, cap, config_schema, alloc);
}

mod_t *mod_base_get()
{
	return &mod_base;
}
