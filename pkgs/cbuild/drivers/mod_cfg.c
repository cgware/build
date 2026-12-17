#include "mod.h"

#include "config_fs.h"
#include "file/cfg_prs.h"
#include "log.h"
#include "mod_base.h"
#include "path.h"
#include "proj_utils.h"

typedef struct mod_cfg_priv_s {
	alloc_t alloc;
	cfg_prs_t prs;
	cfg_t cfg;
} mod_cfg_priv_t;

typedef struct mod_cfg_parsed_s {
	const cfg_t *cfg;
	cfg_var_t root;
	uint vars_cnt;
	size_t strs_cnt;
	arr_t exts;
} mod_cfg_parsed_t;

enum {
	CONFIG_PKG_URI,
	CONFIG_PKG_INC,
	CONFIG_TGT_PREP,
	CONFIG_TGT_CONF,
	CONFIG_TGT_COMP,
	CONFIG_TGT_INST,
	CONFIG_TGT_OUT_PATH,
	CONFIG_TGT_OUT_NAME,
	CONFIG_TGT_OUT_TYPE,
};

static int parse_pkg_deps(config_t *config, uint pkg, const cfg_t *cfg, cfg_var_t var)
{
	int ret = 0;
	cfg_var_t dep_str;
	uint deps = -1;
	void *data;
	cfg_foreach(cfg, var, data, &dep_str)
	{
		strv_t val = {0};
		if (cfg_get_lit(cfg, dep_str, &val)) {
			log_error("cbuild", "mod_cfg", NULL, "invalid dependency");
			ret = 1;
			continue;
		}

		if (config_str_list(config, CONFIG_PKG_DEPS, pkg, -1, CONFIG_ACT_SET, val, &deps)) {
			log_error("cbuild", "mod_cfg", NULL, "failed to set package dependency: %.*s", val.len, val.data);
			ret = 1;
		}
	}
	return ret;
}

static int parse_tgt_deps(config_t *config, uint pkg, uint tgt, const cfg_t *cfg, cfg_var_t var)
{
	int ret = 0;
	cfg_var_t dep_str;
	uint deps = -1;
	void *data;
	cfg_foreach(cfg, var, data, &dep_str)
	{
		strv_t val = {0};
		if (cfg_get_lit(cfg, dep_str, &val)) {
			log_error("cbuild", "mod_cfg", NULL, "invalid dependency");
			ret = 1;
			continue;
		}

		if (config_str_list(config, CONFIG_TGT_DEPS, pkg, tgt, CONFIG_ACT_SET, val, &deps)) {
			log_error("cbuild", "mod_cfg", NULL, "failed to set target dependency: %.*s", val.len, val.data);
			ret = 1;
		}
	}
	return ret;
}

static int discover_cfg_exts(const cfg_t *cfg, cfg_var_t root, arr_t *exts)
{
	int ret = 0;

	void *data;
	cfg_var_t tbl;
	cfg_foreach(cfg, root, data, &tbl)
	{
		strv_t key = cfg_get_key(cfg, tbl);

		if (!strv_eq(key, STRV("ext"))) {
			continue;
		}

		void *ext_data;
		cfg_var_t ext;
		cfg_foreach(cfg, tbl, ext_data, &ext)
		{
			strv_t uri;
			if (cfg_get_str(cfg, ext, &uri)) {
				log_error("cbuild", "mod_cfg", NULL, "invalid extern format");
				ret = 1;
				continue;
			}

			strv_t *cfg_ext = arr_add(exts, NULL);
			if (cfg_ext == NULL) {
				log_error("cbuild", "mod_cfg", NULL, "failed to add extern");
				ret = 1;
				continue;
			}

			*cfg_ext = uri;
		}
	}

	return ret;
}

static int has_cfg_pkg_content(const cfg_t *cfg, cfg_var_t root)
{
	void *data;
	cfg_var_t var;
	cfg_foreach(cfg, root, data, &var)
	{
		if (!strv_eq(cfg_get_key(cfg, var), STRV("ext"))) {
			return 1;
		}
	}

	return 0;
}

static int parse_pkg_uri(mod_t *mod, config_t *config, uint pkg, const cfg_t *cfg, cfg_var_t var)
{
	int ret = 0;
	strv_t val;
	if (cfg_get_str(cfg, var, &val)) {
		log_error("cbuild", "config_cfg", NULL, "invalid uri");
		return 1;
	}
	config_str(config, mod->ops + CONFIG_PKG_URI, pkg, -1, CONFIG_ACT_SET, val);
	return ret;
}

static int parse_pkg_inc(mod_t *mod, config_t *config, uint pkg, const cfg_t *cfg, cfg_var_t var)
{
	int ret = 0;
	strv_t val;
	if (cfg_get_str(cfg, var, &val)) {
		log_error("cbuild", "config_cfg", NULL, "invalid include");
		return 1;
	}
	config_str(config, mod->ops + CONFIG_PKG_INC, pkg, -1, CONFIG_ACT_SET, val);
	return ret;
}

static int parse_cfg_com(mod_t *mod, config_t *config, registry_t *registry, uint pkg, const cfg_t *cfg, cfg_var_t root)
{
	int ret = 0;

	cfg_var_data_t *data;
	cfg_var_t tbl;
	cfg_foreach(cfg, root, data, &tbl)
	{
		strv_t key = cfg_get_key(cfg, tbl);

		if (data->type == CFG_VAR_TBL) {
			strv_t type, filters;
			strv_lsplit(key, ':', &type, &filters);
			config_act_t act = CONFIG_ACT_SET;
			if (type.len > 0 && type.data[0] == '+') {
				act  = CONFIG_ACT_APP;
				type = STRVN(&type.data[1], type.len - 1);
			} else if (type.len > 0 && type.data[0] == '?') {
				act  = CONFIG_ACT_EN;
				type = STRVN(&type.data[1], type.len - 1);
			}

			if (strv_eq(type, STRV("pkg"))) {
				if (filters.data == NULL) {
					log_error("cbuild", "mod_cfg", NULL, "unknown package");
					ret = 1;
					break;
				}

				strv_t filter, name;
				strv_lsplit(filters, '=', &filter, &name);
				if (name.data == NULL) {
					name = filter;
				}

				if (act == CONFIG_ACT_SET) {
					if (registry_find_pkg(registry, name, &pkg)) {
						log_error("cbuild", "mod_cfg", NULL, "package does not exist: %.*s", name.len, name.data);
						ret = 1;
						continue;
					}
				} else {
					registry_add_pkg(registry, name, &pkg);
					config_str_list(config, CONFIG_PKGS, pkg, -1, CONFIG_ACT_APP, name, NULL);
				}

				cfg_var_t var;
				if (cfg_has_var(cfg, tbl, STRV("deps"), &var)) {
					ret |= parse_pkg_deps(config, pkg, cfg, var);
				}
				if (cfg_has_var(cfg, tbl, STRV("uri"), &var)) {
					ret |= parse_pkg_uri(mod, config, pkg, cfg, var);
				}
				if (cfg_has_var(cfg, tbl, STRV("include"), &var)) {
					ret |= parse_pkg_inc(mod, config, pkg, cfg, var);
				}
			} else if (strv_eq(type, STRV("tgt"))) {
				if (filters.data == NULL) {
					log_error("cbuild", "mod_cfg", NULL, "unknown target");
					ret = 1;
					break;
				}

				strv_t filter, name;
				strv_lsplit(filters, '=', &filter, &name);
				if (name.data == NULL) {
					name = filter;
				}

				uint tgt;
				if (act == CONFIG_ACT_SET) {
					if (registry_find_tgt(registry, pkg, name, &tgt)) {
						log_error("cbuild", "mod_cfg", NULL, "target does not exist: %.*s", name.len, name.data);
						ret = 1;
						continue;
					}
				} else {
					registry_add_tgt(registry, pkg, name, &tgt);
					config_str_list(config, CONFIG_TGTS, pkg, tgt, act, name, NULL);
				}

				cfg_var_t var;
				strv_t val;

				if (cfg_has_var(cfg, tbl, STRV("prep"), &var)) {
					cfg_get_str(cfg, var, &val);
					config_str(config, mod->ops + CONFIG_TGT_PREP, pkg, tgt, CONFIG_ACT_SET, val);
				}

				if (cfg_has_var(cfg, tbl, STRV("conf"), &var)) {
					cfg_get_str(cfg, var, &val);
					config_str(config, mod->ops + CONFIG_TGT_CONF, pkg, tgt, CONFIG_ACT_SET, val);
				}

				if (cfg_has_var(cfg, tbl, STRV("comp"), &var)) {
					cfg_get_str(cfg, var, &val);
					config_str(config, mod->ops + CONFIG_TGT_COMP, pkg, tgt, CONFIG_ACT_SET, val);
				}

				if (cfg_has_var(cfg, tbl, STRV("inst"), &var)) {
					cfg_get_str(cfg, var, &val);
					config_str(config, mod->ops + CONFIG_TGT_INST, pkg, tgt, CONFIG_ACT_SET, val);
				}

				if (cfg_has_var(cfg, tbl, STRV("deps"), &var)) {
					ret |= parse_tgt_deps(config, pkg, tgt, cfg, var);
				}

				if (cfg_has_var(cfg, tbl, STRV("out"), &var)) {
					cfg_get_str(cfg, var, &val);
					config_str(config, mod->ops + CONFIG_TGT_OUT_PATH, pkg, tgt, CONFIG_ACT_SET, val);
				}

				if (cfg_has_var(cfg, tbl, STRV("lib"), &var)) {
					cfg_get_str(cfg, var, &val);
					config_str(config, mod->ops + CONFIG_TGT_OUT_NAME, pkg, tgt, CONFIG_ACT_SET, val);
					config_int(config, mod->ops + CONFIG_TGT_OUT_TYPE, pkg, tgt, CONFIG_ACT_SET, TARGET_TGT_TYPE_LIB);
				}

				if (cfg_has_var(cfg, tbl, STRV("exe"), &var)) {
					cfg_get_str(cfg, var, &val);
					config_str(config, mod->ops + CONFIG_TGT_OUT_NAME, pkg, tgt, CONFIG_ACT_SET, val);
					config_int(config, mod->ops + CONFIG_TGT_OUT_TYPE, pkg, tgt, CONFIG_ACT_SET, TARGET_TGT_TYPE_EXE);
				}
			}
		} else {
			if (strv_eq(key, STRV("deps"))) {
				ret |= parse_pkg_deps(config, pkg, cfg, tbl);
			} else if (strv_eq(key, STRV("uri"))) {
				ret |= parse_pkg_uri(mod, config, pkg, cfg, tbl);
			} else if (strv_eq(key, STRV("include"))) {
				ret |= parse_pkg_inc(mod, config, pkg, cfg, tbl);
			}
		}
	}

	return ret;
}

static int mod_cfg_parse(mod_t *mod, fs_t *fs, strv_t path, str_t *buf, alloc_t alloc, dst_t dst, mod_cfg_parsed_t *parsed)
{
	if (mod == NULL || fs == NULL || buf == NULL || parsed == NULL) {
		return 1;
	}

	mod_cfg_priv_t *priv = mod->priv;
	if (priv == NULL) {
		return 1;
	}

	parsed->cfg	 = &priv->cfg;
	parsed->root	 = -1;
	parsed->vars_cnt = priv->cfg.vars.cnt;
	parsed->strs_cnt = priv->cfg.strs.used;
	if (arr_init(&parsed->exts, 1, sizeof(strv_t), alloc) == NULL) {
		return 1;
	}

	if (fs_reads(fs, path, buf)) {
		log_error("cbuild.config", "cannot read '%.*s'", (int)path.len, path.data);
		return 1;
	}

	int ret = cfg_prs_parse(&priv->prs, STRVS(*buf), &priv->cfg, &parsed->root, dst);
	if (ret == 0) {
		ret |= discover_cfg_exts(parsed->cfg, parsed->root, &parsed->exts);
	}

	return ret;
}

static void mod_cfg_parse_reset(mod_t *mod, mod_cfg_parsed_t *parsed)
{
	mod_cfg_priv_t *priv = mod->priv;
	if (priv == NULL) {
		return;
	}

	priv->cfg.vars.cnt  = parsed->vars_cnt;
	priv->cfg.strs.used = parsed->strs_cnt;
	arr_free(&parsed->exts);
}

static int config_cfg_parsed(mod_t *mod, config_t *config, config_t *tmp, const config_schema_t *schema, registry_t *registry,
			     config_sync_plan_t *plan, const mod_cfg_parsed_t *parsed, strv_t cur_path, strv_t name)
{
	if (config == NULL || parsed == NULL || parsed->cfg == NULL) {
		return 1;
	}

	int ret	    = 0;
	int has_pkg = has_cfg_pkg_content(parsed->cfg, parsed->root);

	config_state_t state;
	config_get_state(tmp, &state);

	uint i = 0;
	const strv_t *ext;
	arr_foreach(&parsed->exts, i, ext)
	{
		ret |= config_sync_plan_add_source(plan, cur_path, *ext);
	}

	if (!has_pkg) {
		return ret;
	}

	uint pkg;
	if (registry_add_pkg(registry, name, &pkg)) {
		return 1;
	}
	ret |= config_str_list(tmp, CONFIG_PKGS, pkg, -1, CONFIG_ACT_APP, name, NULL);
	ret |= config_str(tmp, CONFIG_PKG_PATH, pkg, -1, CONFIG_ACT_EN, cur_path);
	ret |= parse_cfg_com(mod, tmp, registry, pkg, parsed->cfg, parsed->root);
	tmp->prio = config->prio + 1;
	ret |= config_merge(config, tmp, state, schema, registry);
	tmp->prio = config->prio;
	config_set_state(tmp, state);

	return ret;
}

static int mod_cfg_config_fs(mod_t *mod, config_t *config, config_t *tmp, const config_schema_t *schema, registry_t *registry,
			     config_sync_plan_t *plan, fs_t *fs, strv_t proj_path, strv_t cur_path, strv_t name, str_t *buf, alloc_t alloc,
			     dst_t dst)
{
	int ret = 0;

	path_t path = {0};
	path_init(&path, proj_path);
	path_push(&path, cur_path);
	path_push(&path, STRV("build.cfg"));

	if (fs_isfile(fs, STRVS(path))) {
		mod_cfg_parsed_t parsed = {0};
		ret			= mod_cfg_parse(mod, fs, STRVS(path), buf, alloc, dst, &parsed) ||
					  config_cfg_parsed(mod, config, tmp, schema, registry, plan, &parsed, cur_path, name);
		mod_cfg_parse_reset(mod, &parsed);
	}

	return ret;
}

static int mod_cfg_apply_val(mod_t *mod, const config_schema_t *schema, const config_t *config, const config_val_t *v, proj_t *proj)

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
	case CONFIG_PKG_URI: {
		strv_t val = strvbuf_get(&config->strs, v->args.s);
		if (proj_set_uri(proj, pkg, val)) {
			log_error("cbuild.config", "invalid package URI: %.*s", (int)val.len, val.data);
			return 1;
		}
		break;
	}
	case CONFIG_PKG_INC: {
		strv_t val = strvbuf_get(&config->strs, v->args.s);
		if (pkg->has_targets) {
			target_t *target;
			list_node_t k = pkg->targets;
			list_foreach(&proj->targets, k, target)
			{
				proj_set_str(proj, target->strs + TGT_STR_INC, val);
			}
		}
		break;
	}
	case CONFIG_TGT_PREP: {
		strv_t val = strvbuf_get(&config->strs, v->args.s);
		proj_set_str(proj, tgt->strs + TGT_STR_PREP, val);
		break;
	}
	case CONFIG_TGT_CONF: {
		strv_t val = strvbuf_get(&config->strs, v->args.s);
		proj_set_str(proj, tgt->strs + TGT_STR_CONF, val);
		break;
	}
	case CONFIG_TGT_COMP: {
		strv_t val = strvbuf_get(&config->strs, v->args.s);
		proj_set_str(proj, tgt->strs + TGT_STR_COMP, val);
		break;
	}
	case CONFIG_TGT_INST: {
		strv_t val = strvbuf_get(&config->strs, v->args.s);
		proj_set_str(proj, tgt->strs + TGT_STR_INST, val);
		break;
	}
	case CONFIG_TGT_OUT_PATH: {
		strv_t val = strvbuf_get(&config->strs, v->args.s);
		proj_set_str(proj, tgt->strs + TGT_STR_OUT, val);
		break;
	}
	case CONFIG_TGT_OUT_NAME: {
		strv_t val = strvbuf_get(&config->strs, v->args.s);
		proj_set_str(proj, tgt->strs + TGT_STR_TGT, val);
		break;
	}
	case CONFIG_TGT_OUT_TYPE: {
		tgt->out_type = v->args.i;
		break;
	}
	}

	return 0;
}

static int mod_cfg_proj_cfg(mod_t *mod, proj_t *proj)
{
	(void)mod;

	uint i = 0;
	const pkg_t *pkg;
	arr_foreach(&proj->pkgs, i, pkg)
	{
		strv_t uri = proj_get_str(proj, pkg->strs + PKG_STR_URI);
		if (uri.len > 0) {
			if (pkg->has_targets) {
				target_t *target;
				list_node_t j = pkg->targets;
				list_foreach(&proj->targets, j, target)
				{
					target->type = TARGET_TYPE_EXT;
				}
			}
		}
	}

	return 0;
}

static int mod_cfg_free(mod_t *mod)
{
	mod_cfg_priv_t *priv = mod->priv;
	if (priv) {
		cfg_free(&priv->cfg);
		cfg_prs_free(&priv->prs);
		alloc_free(&priv->alloc, priv, sizeof(*priv));
		mod->priv = NULL;
	}
	return 0;
}

static int mod_cfg_init(mod_t *mod, uint cap, config_schema_t *config_schema, alloc_t alloc)
{
	mod_cfg_priv_t *priv = alloc_alloc(&alloc, sizeof(*priv));
	if (priv == NULL) {
		return 1;
	}
	*priv	  = (mod_cfg_priv_t){.alloc = alloc};
	mod->priv = priv;

	uint first		      = config_schema->ops.cnt;
	config_schema_op_desc_t ops[] = {
		{.name = STRV("uri"), .scope = CONFIG_SCOPE_PKG, .type = CONFIG_TYPE_STR, .priv = mod},
		{.name = STRV("inc"), .scope = CONFIG_SCOPE_PKG, .type = CONFIG_TYPE_STR, .priv = mod},
		{.name = STRV("prep"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_STR, .priv = mod},
		{.name = STRV("conf"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_STR, .priv = mod},
		{.name = STRV("comp"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_STR, .priv = mod},
		{.name = STRV("inst"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_STR, .priv = mod},
		{.name = STRV("path"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_STR, .priv = mod},
		{.name = STRV("name"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_STR, .priv = mod},
		{.name = STRV("type"), .scope = CONFIG_SCOPE_TGT, .type = CONFIG_TYPE_INT, .priv = mod},

	};

	if (cfg_prs_init(&priv->prs, alloc) == NULL || cfg_init(&priv->cfg, cap * 4, cap * 4, alloc) == NULL ||
	    config_schema_add_ops(config_schema, ops, sizeof(ops))) {
		mod_cfg_free(mod);
		return 1;
	}
	mod->ops = first;
	return 0;
}

static mod_t mod_cfg = {
	.name	   = STRVT("mod_cfg"),
	.init	   = mod_cfg_init,
	.free	   = mod_cfg_free,
	.config_fs = mod_cfg_config_fs,
	.apply_val = mod_cfg_apply_val,
	.proj_cfg  = mod_cfg_proj_cfg,
};

MOD(mod_cfg, &mod_cfg);
