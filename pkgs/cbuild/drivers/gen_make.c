#include "gen.h"

#include "file/make.h"
#include "log.h"
#include "mem.h"
#include "path.h"
#include "proj_graph.h"
#include "sanitizers.h"
#include "vars.h"

typedef struct defines_s {
	strv_t name;
	make_act_t def;
} defines_t;

static void resolve_var(const vars_t *vars, strv_t var, const strv_t *values, str_t *buf)
{
	buf->len = 0;
	str_cat(buf, var);
	vars_replace(vars, buf, values);
}

static int gen_tgt(const proj_t *proj, const vars_t *vars, make_t *make, uint tgt_id, make_act_t inc, const defines_t *defines, arr_t *deps,
		   str_t *buf, alloc_t alloc)
{
	const target_t *target = proj_get_target(proj, tgt_id);

	make_act_t act;

	strv_t svalues[__VARS_CNT] = {
		[ARCH]	 = STRVT("$(ARCH)"),
		[CONFIG] = STRVT("$(CONFIG)"),
	};

	make_var(make, STRV("TN"), MAKE_VAR_INST, &act);
	make_var_add_val(make, act, MSTR(proj_get_str(proj, target->strs + TGT_STR_NAME)));
	make_inc_add_act(make, inc, act);

	strv_t include = proj_get_str(proj, target->strs + TGT_STR_INC);
	if (include.len > 0) {
		if (target->type != TARGET_TYPE_EXT) {
			make_var(make, STRV("$(PN)_$(TN)_HEADERS"), MAKE_VAR_INST, &act);
			if (include.len > 0) {
				make_var_add_val(make, act, MSTR(STRV("$(PKGINC_H)")));
			}
			make_inc_add_act(make, inc, act);
		}

		if ((target->type == TARGET_TYPE_LIB || target->type == TARGET_TYPE_DRV || target->type == TARGET_TYPE_EXT) &&
		    include.len > 0) {
			make_var(make, STRV("$(PN)_$(TN)_INCLUDE"), MAKE_VAR_INST, &act);
			buf->len = 0;
			str_cat(buf, target->type == TARGET_TYPE_EXT ? STRV("$(DIR_TMP_EXT_PKG_SRC_ROOT)") : STRV("$(DIR_PKG)"));
			str_cat(buf, include);
			make_var_add_val(make, act, MSTR(STRVS(*buf)));
			make_inc_add_act(make, inc, act);
		}
	}

	if (target->type != TARGET_TYPE_EXT) {
		deps->cnt = 0;
		proj_graph_transitive_deps(proj, tgt_id, deps, alloc);

		int include_priv = 0;
		if (target->has_incs_priv) {
			make_var(make, STRV("$(PN)_$(TN)_INCLUDE_PRIV"), MAKE_VAR_INST, &act);
			include_priv = 1;

			buf->len = 0;
			str_cat(buf, STRV("$(DIR_PKG)"));
			size_t buf_len = buf->len;

			const uint *inc_id;
			list_node_t j = target->incs_priv;
			list_foreach(&proj->lists, j, inc_id)
			{
				strv_t inc = proj_get_str(proj, *inc_id);

				buf->len = buf_len;
				str_cat(buf, inc);
				make_var_add_val(make, act, MSTR(STRVS(*buf)));
			}
		}

		if (deps->cnt > 0) {
			buf->len = 0;

			size_t buf_len = buf->len;

			uint i = 0;
			const uint *dep;
			arr_foreach(deps, i, dep)
			{
				const target_t *dtarget = proj_get_target(proj, *dep);
				const pkg_t *dpkg	= proj_get_pkg(proj, dtarget->pkg);
				strv_t dinclude		= proj_get_str(proj, dtarget->strs + TGT_STR_INC);
				if (dinclude.len > 0) {
					if (!include_priv) {
						make_var(make, STRV("$(PN)_$(TN)_INCLUDE_PRIV"), MAKE_VAR_INST, &act);
						include_priv = 1;
					}
					str_cat(buf, STRV("$("));
					str_cat(buf, proj_get_str(proj, dpkg->strs + PKG_STR_NAME));
					str_cat(buf, STRV("_"));
					str_cat(buf, proj_get_str(proj, dtarget->strs + TGT_STR_NAME));
					str_cat(buf, STRV("_INCLUDE)"));
					make_var_add_val(make, act, MSTR(STRVS(*buf)));
					buf->len = buf_len;
				}
			}
		}
		if (include_priv) {
			make_inc_add_act(make, inc, act);
		}
	}

	strv_t out = proj_get_str(proj, target->strs + TGT_STR_OUT);

	switch (target->type) {
	case TARGET_TYPE_EXE: {
		make_var(make, STRV("$(PN)_$(TN)_OUT"), MAKE_VAR_REF, &act);
		if (out.len > 0) {
			buf->len = 0;
			str_cat(buf, STRV("$(abspath "));
			str_cat(buf, out);
			str_cat(buf, STRV(")/"));
			make_var_add_val(make, act, MSTR(STRVS(*buf)));

		} else {
			make_var_add_val(make, act, MSTR(STRV("$(DIR_OUT_BIN)")));
		}
		make_inc_add_act(make, inc, act);

		if (deps->cnt > 0) {
			int libs_priv = 0;

			make_act_t libs;

			buf->len = 0;

			size_t buf_len = buf->len;

			uint i = 0;
			const uint *dep;
			arr_foreach(deps, i, dep)
			{
				const target_t *dtarget = proj_get_target(proj, *dep);
				if (dtarget->type == TARGET_TYPE_DRV) {
					continue;
				}

				if (!libs_priv) {
					make_var(make, STRV("$(PN)_$(TN)_LIBS_PRIV"), MAKE_VAR_INST, &libs);
					make_inc_add_act(make, inc, libs);
					libs_priv = 1;
				}

				const pkg_t *dpkg = proj_get_pkg(proj, dtarget->pkg);
				str_cat(buf, proj_get_str(proj, dpkg->strs + PKG_STR_NAME));
				str_cat(buf, STRV("_"));
				str_cat(buf, proj_get_str(proj, dtarget->strs + TGT_STR_NAME));
				make_var_add_val(make, libs, MSTR(STRVS(*buf)));
				buf->len = buf_len;
			}
		}

		int drivers = 0;

		if (deps->cnt > 0) {
			buf->len = 0;

			size_t buf_len = buf->len;

			uint i = 0;
			const uint *dep;
			arr_foreach(deps, i, dep)
			{
				const target_t *dtarget = proj_get_target(proj, *dep);
				const pkg_t *dpkg	= proj_get_pkg(proj, dtarget->pkg);
				if (dtarget->type == TARGET_TYPE_DRV) {
					if (!drivers) {
						make_var(make, STRV("$(PN)_$(TN)_DRIVERS"), MAKE_VAR_INST, &act);
						make_inc_add_act(make, inc, act);
						drivers = 1;
					}
					str_cat(buf, STRV("$("));
					str_cat(buf, proj_get_str(proj, dpkg->strs + PKG_STR_NAME));
					str_cat(buf, STRV("_"));
					str_cat(buf, proj_get_str(proj, dtarget->strs + TGT_STR_NAME));
					str_cat(buf, STRV("_DRIVERS)"));
					make_var_add_val(make, act, MSTR(STRVS(*buf)));
					buf->len = buf_len;
				}
			}
		}

		break;
	}
	case TARGET_TYPE_LIB: {
		make_var(make, STRV("$(PN)_$(TN)_OUT"), MAKE_VAR_REF, &act);
		if (out.len > 0) {
			buf->len = 0;
			str_cat(buf, STRV("$(abspath "));
			str_cat(buf, out);
			str_cat(buf, STRV(")/"));
			make_var_add_val(make, act, MSTR(STRVS(*buf)));

		} else {
			make_var_add_val(make, act, MSTR(STRV("$(DIR_OUT_LIB)")));
		}
		make_inc_add_act(make, inc, act);

		if (target->has_deps) {
			int has_libs = 0;
			make_act_t libs;

			const list_node_t *dep_target_id;
			list_node_t j = target->deps;
			list_foreach(&proj->deps, j, dep_target_id)
			{
				const target_t *dtarget = list_get(&proj->targets, *dep_target_id);
				const pkg_t *dpkg	= proj_get_pkg(proj, dtarget->pkg);

				if (dtarget->type == TARGET_TYPE_DRV) {
					continue;
				}

				if (!has_libs) {
					make_var(make, STRV("$(PN)_$(TN)_LIBS"), MAKE_VAR_INST, &libs);
					make_inc_add_act(make, inc, libs);
					has_libs = 1;
				}

				buf->len = 0;
				str_cat(buf, proj_get_str(proj, dpkg->strs + PKG_STR_NAME));
				str_cat(buf, STRV("_"));
				str_cat(buf, proj_get_str(proj, dtarget->strs + TGT_STR_NAME));
				make_var_add_val(make, libs, MSTR(STRVS(*buf)));
			}
		}

		break;
	}
	case TARGET_TYPE_DRV: {
		make_var(make, STRV("$(PN)_$(TN)_OUT"), MAKE_VAR_REF, &act);
		if (out.len > 0) {
			buf->len = 0;
			str_cat(buf, STRV("$(abspath "));
			str_cat(buf, out);
			str_cat(buf, STRV(")/"));
			make_var_add_val(make, act, MSTR(STRVS(*buf)));

		} else {
			make_var_add_val(make, act, MSTR(STRV("$(DIR_OUT_LIB)")));
		}
		make_inc_add_act(make, inc, act);

		if (target->has_deps) {
			make_act_t libs;
			make_var(make, STRV("$(PN)_$(TN)_LIBS"), MAKE_VAR_INST, &libs);
			make_inc_add_act(make, inc, libs);

			const list_node_t *dep_target_id;
			list_node_t j = target->deps;
			list_foreach(&proj->deps, j, dep_target_id)
			{
				buf->len		= 0;
				const target_t *dtarget = list_get(&proj->targets, *dep_target_id);
				const pkg_t *dpkg	= proj_get_pkg(proj, dtarget->pkg);
				str_cat(buf, proj_get_str(proj, dpkg->strs + PKG_STR_NAME));
				str_cat(buf, STRV("_"));
				str_cat(buf, proj_get_str(proj, dtarget->strs + TGT_STR_NAME));
				make_var_add_val(make, libs, MSTR(STRVS(*buf)));
			}
		}

		strv_t src = proj_get_str(proj, target->strs + TGT_STR_SRC);
		if (src.len > 0) {
			make_var(make, STRV("$(PN)_$(TN)_DRIVERS"), MAKE_VAR_INST, &act);
			make_var_add_val(make, act, MSTR(STRV("$(PKGDRV_C:$(DIR_PKG_DRV)%.c=$(PN)/%.o)")));
			make_inc_add_act(make, inc, act);
		}

		break;
	}
	case TARGET_TYPE_EXT: {
		make_var(make, STRV("$(PN)_$(TN)_SRC"), MAKE_VAR_REF, &act);
		make_var_add_val(make, act, MSTR(STRV("$(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/")));
		make_inc_add_act(make, inc, act);

		make_var(make, STRV("$(PN)_$(TN)_BUILD"), MAKE_VAR_REF, &act);
		make_var_add_val(make, act, MSTR(STRV("$(abspath $(DIR_TMP_EXT_PKG_BUILD))/")));
		make_inc_add_act(make, inc, act);

		make_var(make, STRV("$(PN)_$(TN)_OUT"), MAKE_VAR_REF, &act);
		if (out.len > 0) {
			buf->len = 0;
			str_cat(buf, STRV("$(abspath "));
			str_cat(buf, out);
			str_cat(buf, STRV(")/"));
			make_var_add_val(make, act, MSTR(STRVS(*buf)));

		} else {
			make_var_add_val(make, act, MSTR(STRV("$(abspath $(DIR_OUT_EXT))/")));
		}
		make_inc_add_act(make, inc, act);

		svalues[DIR_PROJ] = STRV("$(abspath $(DIR_PROJ))/");
		strv_t prep = proj_get_str(proj, target->strs + TGT_STR_PREP);
		resolve_var(vars, prep, svalues, buf);
		var_convert(buf, '{', '}', '(', ')');
		if (buf->len > 0) {
			make_var(make, STRV("$(PN)_$(TN)_PREP"), MAKE_VAR_REF, &act);
			make_var_add_val(make, act, MSTR(STRVS(*buf)));
			make_inc_add_act(make, inc, act);
		}

		strv_t conf = proj_get_str(proj, target->strs + TGT_STR_CONF);
		resolve_var(vars, conf, svalues, buf);
		var_convert(buf, '{', '}', '(', ')');
		if (buf->len > 0) {
			make_var(make, STRV("$(PN)_$(TN)_CONF"), MAKE_VAR_REF, &act);
			make_var_add_val(make, act, MSTR(STRVS(*buf)));
			make_inc_add_act(make, inc, act);
		}

		strv_t comp = proj_get_str(proj, target->strs + TGT_STR_COMP);
		resolve_var(vars, comp, svalues, buf);
		var_convert(buf, '{', '}', '(', ')');
		if (buf->len > 0) {
			make_var(make, STRV("$(PN)_$(TN)_COMP"), MAKE_VAR_REF, &act);
			make_var_add_val(make, act, MSTR(STRVS(*buf)));
			make_inc_add_act(make, inc, act);
		}

		strv_t inst = proj_get_str(proj, target->strs + TGT_STR_INST);
		resolve_var(vars, inst, svalues, buf);
		var_convert(buf, '{', '}', '(', ')');
		if (buf->len > 0) {
			make_var(make, STRV("$(PN)_$(TN)_INST"), MAKE_VAR_REF, &act);
			make_var_add_val(make, act, MSTR(STRVS(*buf)));
			make_inc_add_act(make, inc, act);
		}

		strv_t tgt = proj_get_str(proj, target->strs + TGT_STR_TGT);
		resolve_var(vars, tgt, svalues, buf);
		var_convert(buf, '{', '}', '(', ')');
		if (buf->len > 0) {
			make_var(make, STRV("$(PN)_$(TN)_TGT"), MAKE_VAR_REF, &act);
			make_var_add_val(make, act, MSTR(STRVS(*buf)));
			make_inc_add_act(make, inc, act);
		}
		break;
	}
	case TARGET_TYPE_TST: {
		make_var(make, STRV("$(PN)_$(TN)_OUT"), MAKE_VAR_REF, &act);
		if (out.len > 0) {
			buf->len = 0;
			str_cat(buf, STRV("$(abspath "));
			str_cat(buf, out);
			str_cat(buf, STRV(")/"));
			make_var_add_val(make, act, MSTR(STRVS(*buf)));

		} else {
			make_var_add_val(make, act, MSTR(STRV("$(DIR_OUT_TST)")));
		}
		make_inc_add_act(make, inc, act);

		if (deps->cnt > 0) {
			int libs_priv = 0;
			make_act_t libs;

			buf->len = 0;

			size_t buf_len = buf->len;

			uint i = 0;
			const uint *dep;
			arr_foreach(deps, i, dep)
			{
				const target_t *dtarget = proj_get_target(proj, *dep);
				if (dtarget->type == TARGET_TYPE_DRV) {
					continue;
				}

				if (!libs_priv) {
					make_var(make, STRV("$(PN)_$(TN)_LIBS_PRIV"), MAKE_VAR_INST, &libs);
					make_inc_add_act(make, inc, libs);
					libs_priv = 1;
				}

				const pkg_t *dpkg = proj_get_pkg(proj, dtarget->pkg);
				str_cat(buf, proj_get_str(proj, dpkg->strs + PKG_STR_NAME));
				str_cat(buf, STRV("_"));
				str_cat(buf, proj_get_str(proj, dtarget->strs + TGT_STR_NAME));
				make_var_add_val(make, libs, MSTR(STRVS(*buf)));
				buf->len = buf_len;
			}
		}

		int drivers = 0;

		if (deps->cnt > 0) {
			buf->len = 0;

			size_t buf_len = buf->len;

			uint i = 0;
			const uint *dep;
			arr_foreach(deps, i, dep)
			{
				const target_t *dtarget = proj_get_target(proj, *dep);
				const pkg_t *dpkg	= proj_get_pkg(proj, dtarget->pkg);
				if (dtarget->type != TARGET_TYPE_DRV) {
					continue;
				}
				if (!drivers) {
					make_var(make, STRV("$(PN)_$(TN)_DRIVERS"), MAKE_VAR_INST, &act);
					drivers = 1;
				}

				str_cat(buf, STRV("$("));
				str_cat(buf, proj_get_str(proj, dpkg->strs + PKG_STR_NAME));
				str_cat(buf, STRV("_"));
				str_cat(buf, proj_get_str(proj, dtarget->strs + TGT_STR_NAME));
				str_cat(buf, STRV("_DRIVERS)"));
				make_var_add_val(make, act, MSTR(STRVS(*buf)));
				buf->len = buf_len;
			}
		}

		if (drivers) {
			make_inc_add_act(make, inc, act);
		}

		break;
	}
	default:
		break;
	}

	if (target->type != TARGET_TYPE_UNKNOWN) {
		make_eval_def(make, defines[target->type].def, &act);
		make_inc_add_act(make, inc, act);
	}

	return 0;
}

static int gen_pkg(const proj_t *proj, const vars_t *vars, make_t *make, fs_t *fs, uint tgt_id, make_act_t inc,
		   const defines_t *protos_defs, const defines_t *exts_defs, const defines_t *defines, arr_t *deps, str_t *buf,
		   strv_t build_dir, alloc_t alloc)

{
	const target_t *target = proj_get_target(proj, tgt_id);
	const pkg_t *pkg       = proj_get_pkg(proj, target->pkg);

	path_t path = {0};
	path_init(&path, build_dir);
	strv_t pkg_dir = proj_get_str(proj, pkg->strs + PKG_STR_PATH);
	if (pkg_dir.len > 0) {
		fs_mkpath(fs, STRVS(path), pkg_dir);
	}
	path_push(&path, pkg_dir);
	buf->len	= 0;
	strv_t tgt_name = proj_get_str(proj, target->strs + TGT_STR_NAME);
	str_cat(buf, tgt_name);
	str_cat(buf, STRV(".mk"));
	path_push(&path, STRVS(*buf));

	log_info("cbuild", "gen_make", NULL, "generating package: '%.*s'", path.len, path.data);

	make_act_t act;
	make_var(make, STRV("PN"), MAKE_VAR_INST, &act);
	make_var_add_val(make, act, MSTR(proj_get_str(proj, pkg->strs + PKG_STR_NAME)));
	make_inc_add_act(make, inc, act);

	make_var(make, STRV("$(PN)_DIR"), MAKE_VAR_INST, &act);
	strv_t dir = proj_get_str(proj, pkg->strs + PKG_STR_PATH);
	if (dir.len > 0) {
		path_t tmp = {0};
		path_init(&tmp, dir);
		path_push(&tmp, STRV(""));
		make_var_add_val(make, act, MSTR(STRVS(tmp)));
	}
	make_inc_add_act(make, inc, act);

	strv_t source = proj_get_str(proj, pkg->strs + PKG_STR_SOURCE_DIR);
	if (source.len) {
		path_t src;
		path_init_s(&src, source, '/');
		path_push_s(&src, STRV(""), '/');
		make_var(make, STRV("$(PN)_SOURCE_DIR"), MAKE_VAR_INST, &act);
		make_var_add_val(make, act, MSTR(STRVS(src)));
		make_inc_add_act(make, inc, act);
	}

	strv_t uri = proj_get_str(proj, pkg->strs + PKG_STR_URI);
	if (uri.len > 0) {
		make_var(make, STRV("$(PN)_URI"), MAKE_VAR_INST, &act);
		make_var_add_val(make, act, MSTR(uri));
		make_inc_add_act(make, inc, act);

		strv_t uri_file = proj_get_str(proj, pkg->strs + PKG_STR_URI_FILE);
		make_var(make, STRV("$(PN)_URI_FILE"), MAKE_VAR_INST, &act);
		make_var_add_val(make, act, MSTR(uri_file));
		make_inc_add_act(make, inc, act);

		strv_t uri_name = proj_get_str(proj, pkg->strs + PKG_STR_URI_NAME);
		strv_t uri_ver	= proj_get_str(proj, pkg->strs + PKG_STR_URI_VER);
		buf->len	= 0;
		str_cat(buf, uri_name);
		if (uri_ver.len > 0) {
			str_cat(buf, STRV("-"));
			str_cat(buf, uri_ver);
		}
		make_var(make, STRV("$(PN)_URI_NAME"), MAKE_VAR_INST, &act);
		make_var_add_val(make, act, MSTR(STRVS(*buf)));
		make_inc_add_act(make, inc, act);

		strv_t uri_root = proj_get_str(proj, pkg->strs + PKG_STR_URI_DIR);
		if (uri_root.len > 0) {
			make_var(make, STRV("$(PN)_URI_ROOT"), MAKE_VAR_INST, &act);
			make_var_add_val(make, act, MSTR(uri_root));
			make_inc_add_act(make, inc, act);
		}

		if (pkg->uri.proto != PKG_URI_PROTO_UNKNOWN) {
			make_eval_def(make, protos_defs[pkg->uri.proto].def, &act);
			make_inc_add_act(make, inc, act);
		}

		if (pkg->uri.ext != PKG_URI_EXT_UNKNOWN) {
			make_eval_def(make, exts_defs[pkg->uri.ext].def, &act);
			make_inc_add_act(make, inc, act);
		}
	}

	gen_tgt(proj, vars, make, tgt_id, inc, defines, deps, buf, alloc);

	void *file;
	fs_open(fs, STRVS(path), "w", &file);
	make_inc_print(make, inc, DST_FS(fs, file));
	fs_close(fs, file);

	return 0;
}

static void add_target_progress(make_t *make, make_act_t rule)
{
	make_act_t act;
	make_cmd(make, MCMD(STRV("$$(call cbuild_progress,$(PN)_$(TN))")), &act);
	make_rule_add_act(make, rule, act);
}

static void add_compile_goal(make_t *make, make_act_t def)
{
	make_act_t all;
	make_rule(make, MRULE(MSTR(STRV("all"))), 1, &all);
	make_rule_add_depend(make, all, MRULE(MSTR(STRV("$(if $(filter $(CONFIG),$(CONFIGS)),$(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile)"))));
	make_def_add_act(make, def, all);
}

static void add_build_flags(make_t *make, make_act_t root)
{
	make_act_t def, rule, act;
	make_def(make, STRV("_flags"), &def);
	make_add_act(make, root, def);
	make_rule(make, MRULE(MSTR(STRV("$(DIR_OUT_INT).flags"))), 1, &rule);
	make_rule_add_depend(make, rule, MRULE(MSTR(STRV("FORCE"))));
	make_def_add_act(make, def, rule);

	make_cmd(make, MCMD(STRV("@mkdir -p $$(@D)")), &act);
	make_rule_add_act(make, rule, act);
	make_cmd(make,
		 MCMD(STRV("@printf '%s\\n' $(TCC_$(ARCH)) $(FLAGS_$(ARCH)) $(CFLAGS) $(CFLAGS_$(CONFIG)) $(CFLAGS_COV_$(CONFIG)) "
			   "$(LDFLAGS) $(LDFLAGS_$(CONFIG)) > $$@.tmp")),
		 &act);
	make_rule_add_act(make, rule, act);
	make_cmd(make, MCMD(STRV("@if cmp -s $$@.tmp $$@; then rm -f $$@.tmp; else mv $$@.tmp $$@; fi")), &act);
	make_rule_add_act(make, rule, act);
	make_empty(make, &act);
	make_add_act(make, root, act);
	make_cmd(make, MCMD(STRV("$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _flags,$(a),$(c)))))")), &act);
	make_add_act(make, root, act);
	make_empty(make, &act);
	make_add_act(make, root, act);
}

static void add_object_recipe(make_t *make, make_act_t rule, target_type_t type, str_t *buf)
{
	strv_t includes = STRV("$(DIR_PKG_SRC:%=-I%)");
	if (type == TARGET_TYPE_DRV) {
		includes = STRV("$(DIR_PKG_DRV:%=-I%)");
	} else if (type == TARGET_TYPE_TST) {
		includes = STRV("$(DIR_PKG_TST:%=-I%)");
	}

	buf->len = 0;
	str_cat(buf, STRV("$(TCC_$(ARCH)) $(FLAGS_$(ARCH)) -c "));
	str_cat(buf, includes);
	str_cat(buf, STRV(" $($(PN)_$(TN)_INCLUDE_PRIV:%=-I%) $($(PN)_$(TN)_INCLUDE:%=-I%) $(CFLAGS) $(CFLAGS_$(CONFIG))"));
	if (type != TARGET_TYPE_TST) {
		str_cat(buf, STRV(" $(CFLAGS_COV_$(CONFIG))"));
	}
	str_cat(buf, STRV(" -o $$@ $$<"));

	make_act_t act;
	make_rule_add_depend(make, rule, MRULE(MSTR(STRV("$(DIR_OUT_INT).flags"))));
	add_target_progress(make, rule);
	make_cmd(make, MCMD(STRV("@mkdir -pv $$(@D)")), &act);
	make_rule_add_act(make, rule, act);
	make_cmd(make, MCMD(STRVS(*buf)), &act);
	make_rule_add_act(make, rule, act);
	if (type != TARGET_TYPE_TST) {
		make_cmd(make, MCMD(STRV("@$(if $(CFLAGS_COV_$(CONFIG)),rm -f \"$$(@:.o=.gcda)\")")), &act);
		make_rule_add_act(make, rule, act);
	}
}

static int gen_make(const gen_driver_t *drv, const proj_t *proj, strv_t proj_dir, strv_t build_dir)
{
	if (drv == NULL || proj == NULL) {
		return 1;
	}

	int ret = 0;

	path_t path = {0};
	path_init(&path, build_dir);
	path_push(&path, STRV("Makefile"));

	log_info("cbuild", "gen_make", NULL, "generating project: '%.*s'", path.len, path.data);

	vars_t vars = {0};
	vars_init(&vars);
	alloc_t alloc = drv->alloc;

	make_t make = {0};
	if (make_init(&make, 32, 32, 2, 32, alloc) == NULL) {
		return 1;
	}

	make_act_t root, mcurdir, march, mconfig, mopen, act;
	make_var_ext(&make, STRV("CURDIR"), &mcurdir);
	make_ext_set_val(&make, mcurdir, MSTR(STRV(".")));
	root = mcurdir;
	make_var_ext(&make, STRV("ARCHS"), &march);
	make_add_act(&make, root, march);
	make_var_ext(&make, STRV("CONFIGS"), &mconfig);
	make_add_act(&make, root, mconfig);
	make_var_ext(&make, STRV("OPEN"), &mopen);
	make_add_act(&make, root, mopen);

	make_var_var(&make, march, MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("host")));
	make_add_act(&make, root, act);

	make_var_var(&make, mconfig, MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("Debug")));
	make_add_act(&make, root, act);

	make_var_var(&make, mopen, MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("1")));
	make_add_act(&make, root, act);
	make_empty(&make, &act);
	make_add_act(&make, root, act);

	make_var(&make, STRV("BUILD_CONFIGS"), MAKE_VAR_INST, &act);
	make_var_add_val(&make,
			 act,
			 MSTR(STRV("$(CONFIGS) $(if $(filter cov cov_% %/cov,$(MAKECMDGOALS)),$(filter-out $(CONFIGS),Coverage))")));
	make_add_act(&make, root, act);
	make_empty(&make, &act);
	make_add_act(&make, root, act);

	make_var(&make, STRV("EXT_LIB"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV(".a")));
	make_add_act(&make, root, act);
	make_var(&make, STRV("EXT_EXE"), MAKE_VAR_INST, &act);
	make_add_act(&make, root, act);
	make_empty(&make, &act);
	make_add_act(&make, root, act);

	make_var(&make, STRV("LCOV_IGNORE_UNUSED"), MAKE_VAR_INST, &act);
	make_var_add_val(&make,
			 act,
			 MSTR(STRV("$(shell lcov --version 2>/dev/null | awk '/version ([2-9]|[1-9][0-9])/ { printf \"%s\", "
				   "\"--ignore-errors unused\" }')")));
	make_add_act(&make, root, act);
	make_empty(&make, &act);
	make_add_act(&make, root, act);

	path_t tmp = {0};
	str_t buf  = strz(16);

	make_act_t mvars[__VARS_CNT] = {0};

	for (int i = 0; i < __VARS_CNT; i++) {
		strv_t val = vars.vars[i].val;
		switch (i) {
		case CP: {
			val = STRV("cp");
			break;
		}
		case DIR_PROJ: {
			path_calc_rel(build_dir, proj_dir, &tmp);
			val = STRVS(tmp);
			break;
		}
		case DIR_PKG: {
			uint j = 0;
			const pkg_t *pkg;
			arr_foreach(&proj->pkgs, j, pkg)
			{
				if (proj_get_str(proj, pkg->strs + PKG_STR_SOURCE_DIR).len) {
					val = STRV("$(or $($(PN)_SOURCE_DIR),$(DIR_PROJ)$(PKG_DIR))");
					break;
				}
			}
			break;
		}
		case DIR_PKG_DRV_C: {
			continue;
		}
		case DIR_OUT: {
			strv_t poutdir = proj_get_str(proj, proj->outdir);
			if (poutdir.len == 0) {
				break;
			}

			buf.len = 0;
			if (pathv_is_rel(poutdir)) {
				str_cat(&buf, STRV("$(DIR_PROJ)"));
			}
			str_cat(&buf, STRVS(poutdir));
			val = STRVS(buf);
			break;
		}
		case ABS_DIR_OUT_BIN: {
			val = STRV("$(abspath ${DIR_OUT_BIN})/");
			break;
		}
		default:
			break;
		}

		if (val.data == NULL) {
			continue;
		}

		buf.len = 0;
		str_cat(&buf, val);

		var_convert(&buf, '{', '}', '(', ')');

		make_var_type_t type = (vars.vars[i].deps & ((1 << CONFIG) | (1 << PN) | (1 << TN))) ? MAKE_VAR_REF : MAKE_VAR_INST;
		make_var(&make, vars.vars[i].name, type, &mvars[i]);
		if (buf.len > 0) {
			make_var_add_val(&make, mvars[i], MSTR(STRVS(buf)));
		}
		make_add_act(&make, root, mvars[i]);
	}

	make_empty(&make, &act);
	make_add_act(&make, root, act);

	make_var(&make, STRV("TCC_host"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("$(CC)")));
	make_add_act(&make, root, act);
	make_var(&make, STRV("FLAGS_host"), MAKE_VAR_INST, &act);
	make_add_act(&make, root, act);
	make_var(&make, STRV("TCC_x64"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("$(CC)")));
	make_add_act(&make, root, act);
	make_var(&make, STRV("FLAGS_x64"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("-m64")));
	make_add_act(&make, root, act);
	make_var(&make, STRV("TCC_x86"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("$(CC)")));
	make_add_act(&make, root, act);
	make_var(&make, STRV("FLAGS_x86"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("-m32")));
	make_add_act(&make, root, act);
	make_empty(&make, &act);
	make_add_act(&make, root, act);

	make_var(&make, STRV("CFLAGS"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("-Wall -Wextra -Werror -pedantic")));
	make_add_act(&make, root, act);

	make_var(&make, STRV("CFLAGS_Debug"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("-O0 -ggdb")));
	make_add_act(&make, root, act);
	make_var(&make, STRV("CFLAGS_Release"), MAKE_VAR_INST, &act);
	make_add_act(&make, root, act);
	make_var(&make, STRV("CFLAGS_Coverage"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("$(CFLAGS_Debug)")));
	make_add_act(&make, root, act);
	make_var(&make, STRV("CFLAGS_COV_Coverage"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("-coverage")));
	make_add_act(&make, root, act);
	make_var(&make, STRV("CFLAGS_ASan"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV(ASAN_CFLAGS)));
	make_add_act(&make, root, act);
	make_var(&make, STRV("CFLAGS_UBSan"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV(UBSAN_CFLAGS)));
	make_add_act(&make, root, act);
	make_var(&make, STRV("LDFLAGS"), MAKE_VAR_INST, &act);
	make_add_act(&make, root, act);
	make_var(&make, STRV("LDFLAGS_Debug"), MAKE_VAR_INST, &act);
	make_add_act(&make, root, act);
	make_var(&make, STRV("LDFLAGS_Release"), MAKE_VAR_INST, &act);
	make_add_act(&make, root, act);
	make_var(&make, STRV("LDFLAGS_Coverage"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV("-coverage")));
	make_add_act(&make, root, act);
	make_var(&make, STRV("LDFLAGS_ASan"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV(ASAN_LDFLAGS)));
	make_add_act(&make, root, act);
	make_var(&make, STRV("LDFLAGS_UBSan"), MAKE_VAR_INST, &act);
	make_var_add_val(&make, act, MSTR(STRV(UBSAN_LDFLAGS)));
	make_add_act(&make, root, act);
	make_empty(&make, &act);
	make_add_act(&make, root, act);

	enum {
		PKGSRC_C,
		PKGSRC_H,
		PKGDRV_C,
		PKGDRV_H,
		PKGTST_C,
		PKGTST_H,
		PKGINC_H,
	};

	struct {
		strv_t name;
		strv_t val;
		make_act_t var;
	} pkgfiles[] = {
		[PKGSRC_C] = {STRVT("PKGSRC_C"),
			      STRVT("$(filter-out $(DIR_PKG_SRC)windows/%,$(shell find $(DIR_PKG_SRC) -type f -name '*.c' 2>/dev/null))")},
		[PKGSRC_H] = {STRVT("PKGSRC_H"), STRVT("$(shell find $(DIR_PKG_SRC) -type f -name '*.h' 2>/dev/null)")},
		[PKGDRV_C] = {STRVT("PKGDRV_C"),
			      STRVT("$(filter-out $(DIR_PKG_DRV)windows/%,$(shell find $(DIR_PKG_DRV) -type f -name '*.c' 2>/dev/null))")},
		[PKGDRV_H] = {STRVT("PKGDRV_H"), STRVT("$(shell find $(DIR_PKG_DRV) -type f -name '*.h' 2>/dev/null)")},
		[PKGTST_C] = {STRVT("PKGTST_C"),
			      STRVT("$(filter-out $(DIR_PKG_TST)windows/%,$(shell find $(DIR_PKG_TST) -type f -name '*.c' 2>/dev/null))")},
		[PKGTST_H] = {STRVT("PKGTST_H"), STRVT("$(shell find $(DIR_PKG_TST) -type f -name '*.h' 2>/dev/null)")},
		[PKGINC_H] = {STRVT("PKGINC_H"), STRVT("$(shell find $(DIR_PKG_INC) -type f -name '*.h' 2>/dev/null)")},
	};

	for (size_t i = 0; i < sizeof(pkgfiles) / sizeof(pkgfiles[0]); i++) {
		make_var(&make, pkgfiles[i].name, MAKE_VAR_REF, &act);
		make_var_add_val(&make, act, MSTR(pkgfiles[i].val));
		make_add_act(&make, root, act);
		pkgfiles[i].var = act;
	}
	make_empty(&make, &act);
	make_add_act(&make, root, act);

	enum {
		PKGSRC_OBJ,
		PKGSRC_GCDA,
		PKGDRV_OBJ,
		PKGDRV_GCDA,
		PKGTST_OBJ,
		PKGTST_GCDA,
	};

	struct {
		strv_t name;
		strv_t val;
		make_act_t var;
	} objs[] = {
		[PKGSRC_OBJ]  = {STRVT("PKGSRC_OBJ"), STRVT("$(patsubst $(DIR_PKG_SRC)%.c,$(DIR_OUT_INT_SRC)%.o,$(PKGSRC_C))")},
		[PKGSRC_GCDA] = {STRVT("PKGSRC_GCDA"), STRVT("$(patsubst %.o,%.gcda,$(PKGSRC_OBJ))")},
		[PKGDRV_OBJ]  = {STRVT("PKGDRV_OBJ"), STRVT("$(patsubst $(DIR_PKG_DRV)%.c,$(DIR_OUT_DRV_PKG)%.o,$(PKGDRV_C))")},
		[PKGDRV_GCDA] = {STRVT("PKGDRV_GCDA"), STRVT("$(patsubst %.o,%.gcda,$(PKGDRV_OBJ))")},
		[PKGTST_OBJ]  = {STRVT("PKGTST_OBJ"), STRVT("$(patsubst $(DIR_PKG_TST)%.c,$(DIR_OUT_INT_TST)%.o,$(PKGTST_C))")},
		[PKGTST_GCDA] = {STRVT("PKGTST_GCDA"), STRVT("$(patsubst %.o,%.gcda,$(PKGTST_OBJ))")},
	};

	for (size_t i = 0; i < sizeof(objs) / sizeof(objs[0]); i++) {
		make_var(&make, objs[i].name, MAKE_VAR_REF, &act);
		make_var_add_val(&make, act, MSTR(objs[i].val));
		make_add_act(&make, root, act);
		objs[i].var = act;
	}
	make_empty(&make, &act);
	make_add_act(&make, root, act);

	make_var(&make, STRV("ARCH"), MAKE_VAR_REF, &act);
	make_var_add_val(&make, act, MSTR(STRV("$1")));
	make_add_act(&make, root, act);

	make_var(&make, STRV("CONFIG"), MAKE_VAR_REF, &act);
	make_var_add_val(&make, act, MSTR(STRV("$2")));
	make_add_act(&make, root, act);

	make_empty(&make, &act);
	make_add_act(&make, root, act);

	make_act_t phony;
	make_phony(&make, &phony);
	make_add_act(&make, root, phony);
	make_rule_add_depend(&make, phony, MRULE(MSTR(STRV("all"))));
	make_rule_add_depend(&make, phony, MRULE(MSTR(STRV("test"))));
	make_rule_add_depend(&make, phony, MRULE(MSTR(STRV("cov"))));
	make_rule_add_depend(&make, phony, MRULE(MSTR(STRV("FORCE"))));

	make_rule(&make, MRULE(MSTR(STRV("all"))), 1, &act);
	make_add_act(&make, root, act);

	add_build_flags(&make, root);

	defines_t protos_defs[] = {
		[PKG_URI_PROTO_GIT]   = {STRVT("fetch_git")},
		[PKG_URI_PROTO_HTTPS] = {STRVT("fetch_wget")},
	};

	defines_t exts_defs[] = {
		[PKG_URI_EXT_ZIP] = {STRVT("ext_zip")},
		[PKG_URI_EXT_TAR] = {STRVT("ext_tar")},
	};

	defines_t defines[] = {
		[TARGET_TYPE_EXE] = {STRVT("exe")},
		[TARGET_TYPE_LIB] = {STRVT("lib")},
		[TARGET_TYPE_DRV] = {STRVT("drv")},
		[TARGET_TYPE_EXT] = {STRVT("ext")},
		[TARGET_TYPE_TST] = {STRVT("test")},
	};

	int protos[__PKG_URI_PROTO_MAX] = {0};
	int exts[__PKG_URI_EXT_MAX]	= {0};
	int types[__TARGET_TYPE_MAX]	= {0};

	uint i = 0;
	const pkg_t *pkg;
	arr_foreach(&proj->pkgs, i, pkg)
	{
		if (proj_get_str(proj, pkg->strs + PKG_STR_URI).len > 0) {
			protos[pkg->uri.proto] = 1;
			exts[pkg->uri.ext]     = 1;
		}
	}

	i = 0;
	const target_t *target;
	list_foreach_all(&proj->targets, i, target)
	{
		types[target->type] = 1;
	}

	if (protos[PKG_URI_PROTO_HTTPS]) {
		make_act_t def;
		make_def(&make, protos_defs[PKG_URI_PROTO_HTTPS].name, &def);
		make_add_act(&make, root, def);
		protos_defs[PKG_URI_PROTO_HTTPS].def = def;

		make_act_t dl;
		make_rule(&make, MRULE(MSTR(STRV("$(DIR_TMP_DL)$(PKG_URI_FILE)"))), 1, &dl);
		make_def_add_act(&make, def, dl);

		make_cmd(&make, MCMD(STRV("@mkdir -pv $$(@D)")), &act);
		make_rule_add_act(&make, dl, act);
		make_cmd(&make, MCMD(STRV("wget $(PKG_URI) -O $$@")), &act);
		make_rule_add_act(&make, dl, act);

		make_empty(&make, &act);
		make_add_act(&make, root, act);
	}

	if (exts[PKG_URI_EXT_ZIP]) {
		make_act_t def;
		make_def(&make, exts_defs[PKG_URI_EXT_ZIP].name, &def);
		make_add_act(&make, root, def);
		exts_defs[PKG_URI_EXT_ZIP].def = def;

		make_act_t ext;
		make_rule(&make, MRULE(MSTR(STRV("$(DIR_TMP_EXT_PKG_SRC)"))), 1, &ext);
		make_rule_add_depend(&make, ext, MRULE(MSTR(STRV("$(DIR_TMP_DL)$(PKG_URI_FILE)"))));
		make_def_add_act(&make, def, ext);

		make_cmd(&make, MCMD(STRV("@mkdir -pv $$(@D)")), &act);
		make_rule_add_act(&make, ext, act);
		make_cmd(&make, MCMD(STRV("unzip $$< -d $$@")), &act);
		make_rule_add_act(&make, ext, act);

		make_empty(&make, &act);
		make_add_act(&make, root, act);
	}

	if (exts[PKG_URI_EXT_TAR]) {
		make_act_t def;
		make_def(&make, exts_defs[PKG_URI_EXT_TAR].name, &def);
		make_add_act(&make, root, def);
		exts_defs[PKG_URI_EXT_TAR].def = def;

		make_act_t ext;
		make_rule(&make, MRULE(MSTR(STRV("$(DIR_TMP_EXT_PKG_SRC)"))), 1, &ext);
		make_rule_add_depend(&make, ext, MRULE(MSTR(STRV("$(DIR_TMP_DL)$(PKG_URI_FILE)"))));
		make_def_add_act(&make, def, ext);

		make_cmd(&make, MCMD(STRV("@mkdir -pv $$(@D)")), &act);
		make_rule_add_act(&make, ext, act);
		make_cmd(&make, MCMD(STRV("tar -xf $$< -C $$@")), &act);
		make_rule_add_act(&make, ext, act);

		make_empty(&make, &act);
		make_add_act(&make, root, act);
	}

	if (types[TARGET_TYPE_EXE]) {
		buf.len = 0;
		str_cat(&buf, STRV("_"));
		str_cat(&buf, defines[TARGET_TYPE_EXE].name);

		make_act_t def;
		make_def(&make, STRVS(buf), &def);
		make_add_act(&make, root, def);

		make_var(&make, STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)"), MAKE_VAR_INST, &act);
		make_var_add_val(&make, act, MVAR(mvars[DIR_OUT_BIN_FILE]));
		make_def_add_act(&make, def, act);
		make_empty(&make, &act);
		make_def_add_act(&make, def, act);

		add_compile_goal(&make, def);

		make_act_t def_phony;
		make_phony(&make, &def_phony);
		make_def_add_act(&make, def, def_phony);

		make_rule_add_depend(&make, def_phony, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/compile")));
		make_act_t def_compile;
		make_rule(&make, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/compile")), 1, &def_compile);
		make_rule_add_depend(&make, def_compile, MRULE(MVAR(mvars[DIR_OUT_BIN_FILE])));
		make_def_add_act(&make, def, def_compile);

		make_act_t def_rule_target;
		make_rule(&make, MRULE(MVAR(mvars[DIR_OUT_BIN_FILE])), 1, &def_rule_target);
		make_rule_add_depend(&make, def_rule_target, MRULE(MSTR(STRV("$($(PN)_$(TN)_DRIVERS:%=$(DIR_OUT_DRV)%)"))));
		make_rule_add_depend(&make, def_rule_target, MRULE(MVAR(objs[PKGSRC_OBJ].var)));
		make_rule_add_depend(&make, def_rule_target, MRULE(MSTR(STRV("$($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG)))"))));
		make_def_add_act(&make, def, def_rule_target);

		add_target_progress(&make, def_rule_target);
		make_cmd(&make, MCMD(STRV("@mkdir -pv $$(@D)")), &act);
		make_rule_add_act(&make, def_rule_target, act);
		make_cmd(&make,
			 MCMD(STRV("$(TCC_$(ARCH)) $(FLAGS_$(ARCH)) $(LDFLAGS) $(LDFLAGS_$(CONFIG)) -o $$@ $(PKGSRC_OBJ) "
				   "$($(PN)_$(TN)_DRIVERS:%=$(DIR_OUT_DRV)%) $($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG)))")),
			 &act);
		make_rule_add_act(&make, def_rule_target, act);

		make_act_t def_rule_obj;
		make_rule(&make, MRULE(MSTR(STRV("$(DIR_OUT_INT_SRC)%.o"))), 1, &def_rule_obj);
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$(DIR_PKG_SRC)%.c"))));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MVAR(pkgfiles[PKGSRC_H].var)));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$($(PN)_$(TN)_HEADERS)"))));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG)))"))));
		add_object_recipe(&make, def_rule_obj, TARGET_TYPE_EXE, &buf);
		make_def_add_act(&make, def, def_rule_obj);

		make_empty(&make, &act);
		make_add_act(&make, root, act);

		make_def(&make, defines[TARGET_TYPE_EXE].name, &def);
		make_add_act(&make, root, def);
		defines[TARGET_TYPE_EXE].def = def;

		buf.len = 0;
		str_cat(&buf, STRV("$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _"));
		str_cat(&buf, defines[TARGET_TYPE_EXE].name);
		str_cat(&buf, STRV(",$(a),$(c)))))"));

		make_cmd(&make, MCMD(STRVS(buf)), &act);
		make_def_add_act(&make, def, act);

		make_empty(&make, &act);
		make_add_act(&make, root, act);
	}

	if (types[TARGET_TYPE_LIB]) {
		buf.len = 0;
		str_cat(&buf, STRV("_"));
		str_cat(&buf, defines[TARGET_TYPE_LIB].name);

		make_act_t def;
		make_def(&make, STRVS(buf), &def);
		make_add_act(&make, root, def);

		make_var(&make, STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)"), MAKE_VAR_INST, &act);
		make_var_add_val(&make, act, MVAR(mvars[DIR_OUT_LIB_FILE]));
		make_def_add_act(&make, def, act);
		make_empty(&make, &act);
		make_def_add_act(&make, def, act);

		make_var(&make, STRV("GCDA_$(ARCH)_$(CONFIG)"), MAKE_VAR_APP, &act);
		make_var_add_val(&make, act, MVAR(objs[PKGSRC_GCDA].var));
		make_def_add_act(&make, def, act);
		make_empty(&make, &act);
		make_def_add_act(&make, def, act);

		add_compile_goal(&make, def);

		make_act_t def_phony;
		make_phony(&make, &def_phony);
		make_def_add_act(&make, def, def_phony);

		make_rule_add_depend(&make, def_phony, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/compile")));
		make_act_t def_compile;
		make_rule(&make, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/compile")), 1, &def_compile);
		make_rule_add_depend(&make, def_compile, MRULE(MVAR(mvars[DIR_OUT_LIB_FILE])));
		make_def_add_act(&make, def, def_compile);

		make_act_t def_rule_target;
		make_rule(&make, MRULE(MVAR(mvars[DIR_OUT_LIB_FILE])), 1, &def_rule_target);
		make_rule_add_depend(&make, def_rule_target, MRULE(MVAR(objs[PKGSRC_OBJ].var)));
		add_target_progress(&make, def_rule_target);
		make_cmd(&make, MCMD(STRV("@mkdir -pv $$(@D)")), &act);
		make_rule_add_act(&make, def_rule_target, act);
		make_cmd(&make, MCMD(STRV("ar rcs $$@ $(PKGSRC_OBJ)")), &act);
		make_rule_add_act(&make, def_rule_target, act);
		make_def_add_act(&make, def, def_rule_target);

		make_act_t def_rule_obj;
		make_rule(&make, MRULE(MSTR(STRV("$(DIR_OUT_INT_SRC)%.o"))), 1, &def_rule_obj);
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$(DIR_PKG_SRC)%.c"))));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MVAR(pkgfiles[PKGSRC_H].var)));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$($(PN)_$(TN)_HEADERS)"))));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$($(PN)_$(TN)_LIBS:%=$$(%_$(ARCH)_$(CONFIG)))"))));
		add_object_recipe(&make, def_rule_obj, TARGET_TYPE_LIB, &buf);
		make_def_add_act(&make, def, def_rule_obj);

		make_empty(&make, &act);
		make_add_act(&make, root, act);

		make_def(&make, defines[TARGET_TYPE_LIB].name, &def);
		make_add_act(&make, root, def);
		defines[TARGET_TYPE_LIB].def = def;

		buf.len = 0;
		str_cat(&buf, STRV("$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _"));
		str_cat(&buf, defines[TARGET_TYPE_LIB].name);
		str_cat(&buf, STRV(",$(a),$(c)))))"));

		make_cmd(&make, MCMD(STRVS(buf)), &act);
		make_def_add_act(&make, def, act);

		make_empty(&make, &act);
		make_add_act(&make, root, act);
	}

	if (types[TARGET_TYPE_DRV]) {
		buf.len = 0;
		str_cat(&buf, STRV("_"));
		str_cat(&buf, defines[TARGET_TYPE_DRV].name);

		make_act_t def;
		make_def(&make, STRVS(buf), &def);
		make_add_act(&make, root, def);

		make_var(&make, STRV("GCDA_$(ARCH)_$(CONFIG)"), MAKE_VAR_APP, &act);
		make_var_add_val(&make, act, MVAR(objs[PKGDRV_GCDA].var));
		make_def_add_act(&make, def, act);
		make_empty(&make, &act);
		make_def_add_act(&make, def, act);

		add_compile_goal(&make, def);

		make_act_t def_phony;
		make_phony(&make, &def_phony);
		make_def_add_act(&make, def, def_phony);

		make_rule_add_depend(&make, def_phony, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/compile")));
		make_act_t def_compile;
		make_rule(&make, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/compile")), 1, &def_compile);
		make_rule_add_depend(&make, def_compile, MRULE(MVAR(objs[PKGDRV_OBJ].var)));
		make_def_add_act(&make, def, def_compile);

		make_act_t def_rule_obj;
		make_rule(&make, MRULE(MSTR(STRV("$(DIR_OUT_DRV_PKG)%.o"))), 1, &def_rule_obj);
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$(DIR_PKG_DRV)%.c"))));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MVAR(pkgfiles[PKGDRV_H].var)));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$($(PN)_$(TN)_HEADERS)"))));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$($(PN)_$(TN)_LIBS:%=$$(%_$(ARCH)_$(CONFIG)))"))));
		add_object_recipe(&make, def_rule_obj, TARGET_TYPE_DRV, &buf);
		make_def_add_act(&make, def, def_rule_obj);

		make_empty(&make, &act);
		make_add_act(&make, root, act);

		make_def(&make, defines[TARGET_TYPE_DRV].name, &def);
		make_add_act(&make, root, def);
		defines[TARGET_TYPE_DRV].def = def;

		buf.len = 0;
		str_cat(&buf, STRV("$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _"));
		str_cat(&buf, defines[TARGET_TYPE_DRV].name);
		str_cat(&buf, STRV(",$(a),$(c)))))"));

		make_cmd(&make, MCMD(STRVS(buf)), &act);
		make_def_add_act(&make, def, act);

		make_empty(&make, &act);
		make_add_act(&make, root, act);
	}

	if (types[TARGET_TYPE_EXT]) {
		buf.len = 0;
		str_cat(&buf, STRV("_"));
		str_cat(&buf, defines[TARGET_TYPE_EXT].name);

		make_act_t def;
		make_def(&make, STRVS(buf), &def);
		make_add_act(&make, root, def);

		make_var(&make, STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)"), MAKE_VAR_INST, &act);
		make_var_add_val(&make, act, MVAR(mvars[DIR_OUT_EXT_FILE]));
		make_def_add_act(&make, def, act);
		make_empty(&make, &act);
		make_def_add_act(&make, def, act);

		add_compile_goal(&make, def);

		make_act_t def_phony;
		make_phony(&make, &def_phony);
		make_def_add_act(&make, def, def_phony);

		make_rule_add_depend(&make, def_phony, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/compile")));
		make_act_t def_compile;
		make_rule(&make, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/compile")), 1, &def_compile);
		make_rule_add_depend(&make, def_compile, MRULE(MVAR(mvars[DIR_OUT_EXT_FILE])));
		make_def_add_act(&make, def, def_compile);

		make_act_t def_rule_target;
		make_rule(&make, MRULE(MVAR(mvars[DIR_OUT_EXT_FILE])), 1, &def_rule_target);
		make_rule_add_depend(&make, def_rule_target, MRULE(MSTR(STRV("$(DIR_TMP_EXT_PKG_SRC)"))));
		make_def_add_act(&make, def, def_rule_target);

		add_target_progress(&make, def_rule_target);
		make_cmd(&make, MCMD(STRV("@mkdir -pv $$(@D) $(DIR_TMP_EXT_PKG_BUILD)")), &act);
		make_rule_add_act(&make, def_rule_target, act);

		make_cmd(&make, MCMD(STRV("cd $(TGT_BUILD) && $(if $(strip $(TGT_PREP)),$(TGT_PREP),:)")), &act);
		make_rule_add_act(&make, def_rule_target, act);

		make_cmd(&make, MCMD(STRV("cd $(TGT_BUILD) && $(if $(strip $(TGT_CONF)),$(TGT_CONF),:)")), &act);
		make_rule_add_act(&make, def_rule_target, act);

		make_cmd(&make, MCMD(STRV("cd $(TGT_BUILD) && $(if $(strip $(TGT_COMP)),$(TGT_COMP),:)")), &act);
		make_rule_add_act(&make, def_rule_target, act);

		make_cmd(&make, MCMD(STRV("cd $(TGT_BUILD) && $(if $(strip $(TGT_INST)),$(TGT_INST),:)")), &act);
		make_rule_add_act(&make, def_rule_target, act);

		make_empty(&make, &act);
		make_add_act(&make, root, act);

		make_def(&make, defines[TARGET_TYPE_EXT].name, &def);
		make_add_act(&make, root, def);
		defines[TARGET_TYPE_EXT].def = def;

		buf.len = 0;
		str_cat(&buf, STRV("$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _"));
		str_cat(&buf, defines[TARGET_TYPE_EXT].name);
		str_cat(&buf, STRV(",$(a),$(c)))))"));

		make_cmd(&make, MCMD(STRVS(buf)), &act);
		make_def_add_act(&make, def, act);

		make_empty(&make, &act);
		make_add_act(&make, root, act);
	}

	if (types[TARGET_TYPE_TST]) {
		make_var(&make, STRV("cbuild_run"), MAKE_VAR_REF, &act);
		make_var_add_val(&make, act, MSTR(STRV("$(if $(CBUILD_LAUNCHER),\"$$CBUILD_LAUNCHER\" --run)")));
		make_add_act(&make, root, act);
		make_var(&make, STRV("COV_PROFILE_DIR"), MAKE_VAR_REF, &act);
		make_var_add_val(&make, act, MSTR(STRV("$(abspath $(DIR_OUT_INT)$(PN)/cov)")));
		make_add_act(&make, root, act);
		make_empty(&make, &act);
		make_add_act(&make, root, act);

		buf.len = 0;
		str_cat(&buf, STRV("_"));
		str_cat(&buf, defines[TARGET_TYPE_TST].name);

		make_act_t def;
		make_def(&make, STRVS(buf), &def);
		make_add_act(&make, root, def);

		make_var(&make, STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)"), MAKE_VAR_INST, &act);
		make_var_add_val(&make, act, MVAR(mvars[DIR_OUT_TST_FILE]));
		make_def_add_act(&make, def, act);
		make_empty(&make, &act);
		make_def_add_act(&make, def, act);

		add_compile_goal(&make, def);

		make_act_t def_test;
		make_rule(&make, MRULE(MSTR(STRV("test"))), 1, &def_test);
		make_rule_add_depend(&make,
				     def_test,
				     MRULE(MSTR(STRV("$(if $(filter $(CONFIG),$(CONFIGS)),$(PN)_$(TN)_$(ARCH)_$(CONFIG)/test)"))));
		make_def_add_act(&make, def, def_test);

		make_act_t def_phony;
		make_phony(&make, &def_phony);
		make_def_add_act(&make, def, def_phony);

		make_rule_add_depend(&make, def_phony, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/compile")));
		make_act_t def_compile;
		make_rule(&make, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/compile")), 1, &def_compile);
		make_rule_add_depend(&make, def_compile, MRULE(MVAR(mvars[DIR_OUT_TST_FILE])));
		make_def_add_act(&make, def, def_compile);

		make_rule_add_depend(&make, def_phony, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/test")));
		make_act_t def_run_test;
		make_rule(&make, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/test")), 1, &def_run_test);
		make_rule_add_depend(&make, def_run_test, MRULE(MSTR(STRV("$(DIR_OUT_INT)$(PN)/.test"))));
		make_def_add_act(&make, def, def_run_test);

		make_act_t def_dottest;
		make_rule(&make, MRULE(MSTR(STRV("$(DIR_OUT_INT)$(PN)/.test"))), 1, &def_dottest);
		make_rule_add_depend(&make, def_dottest, MRULE(MVAR(mvars[DIR_OUT_TST_FILE])));
		make_cmd(&make, MCMD(STRV("$$(cbuild_run) $(DIR_OUT_TST_FILE)")), &act);
		make_rule_add_act(&make, def_dottest, act);
		make_cmd(&make, MCMD(STRV("@touch $(DIR_OUT_INT)$(PN)/.test")), &act);
		make_rule_add_act(&make, def_dottest, act);
		make_def_add_act(&make, def, def_dottest);

		make_rule_add_depend(&make, def_phony, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/cov")));

		make_act_t if_coverage;
		make_ifeq(&make, MSTR(STRV("$(CONFIG)")), MSTR(STRV("Coverage")), &if_coverage);
		make_def_add_act(&make, def, if_coverage);

		make_act_t def_cov;
		make_rule(&make, MRULE(MSTR(STRV("cov_$(ARCH)_$(CONFIG)"))), 1, &def_cov);
		make_rule_add_depend(&make, def_cov, MRULE(MSTR(STRV("$(DIR_OUT_INT)$(PN)/lcov.info"))));
		make_if_add_true_act(&make, if_coverage, def_cov);

		make_act_t def_run_cov;
		make_rule(&make, MRULEACT(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)")), STRV("/cov")), 1, &def_run_cov);
		make_rule_add_depend(&make, def_run_cov, MRULE(MSTR(STRV("$(DIR_OUT_INT)$(PN)/lcov.info"))));
		make_if_add_true_act(&make, if_coverage, def_run_cov);

		make_act_t if_gcda;
		make_ifneq(&make, MSTR(STRV("$(PKGSRC_GCDA)$(PKGDRV_GCDA)")), MSTR(STRV_NULL), &if_gcda);
		make_rule_add_act(&make, def_run_cov, if_gcda);
		make_cmd(&make, MCMD(STRV("mkdir -pv $(DIR_TMP_COV)")), &act);
		make_if_add_true_act(&make, if_gcda, act);
		make_cmd(&make, MCMD(STRV("genhtml -q -o $(DIR_TMP_COV) $$^")), &act);
		make_if_add_true_act(&make, if_gcda, act);

		make_act_t if_open;
		make_ifeq(&make, MSTR(STRV("$(OPEN)")), MSTR(STRV("1")), &if_open);
		make_if_add_true_act(&make, if_gcda, if_open);
		make_cmd(&make, MCMD(STRV("$$(cbuild_run) open $(DIR_TMP_COV)index.html")), &act);
		make_if_add_true_act(&make, if_open, act);

		make_act_t def_lcov;
		make_rule(&make, MRULE(MSTR(STRV("$(DIR_OUT_INT)$(PN)/lcov.info"))), 1, &def_lcov);
		make_rule_add_depend(&make, def_lcov, MRULE(MVAR(mvars[DIR_OUT_TST_FILE])));
		make_cmd(&make, MCMD(STRV("rm -rf $(COV_PROFILE_DIR)")), &act);
		make_rule_add_act(&make, def_lcov, act);
		make_cmd(&make, MCMD(STRV("mkdir -p $(COV_PROFILE_DIR)/capture")), &act);
		make_rule_add_act(&make, def_lcov, act);
		make_cmd(&make, MCMD(STRV("$$(cbuild_run) env GCOV_PREFIX=$(COV_PROFILE_DIR) GCOV_PREFIX_STRIP=0 $(DIR_OUT_TST_FILE)")), &act);
		make_rule_add_act(&make, def_lcov, act);

		make_ifneq(&make, MSTR(STRV("$(PKGSRC_GCDA)$(PKGDRV_GCDA)")), MSTR(STRV_NULL), &if_gcda);
		make_rule_add_act(&make, def_lcov, if_gcda);
		// GCOV_PREFIX relocates counters. Pair them with the notes from the same objects for gcov.
		make_cmd(&make,
			 MCMD(STRV("for data in $(abspath $(PKGSRC_GCDA) $(PKGDRV_GCDA)); do "
				   "if [ -f \"$(COV_PROFILE_DIR)$$$$data\" ]; then "
				   "dir=\"$(COV_PROFILE_DIR)/capture$$$${data%/*}\"; mkdir -p \"$$$$dir\" && "
				   "cp \"$(COV_PROFILE_DIR)$$$$data\" \"$$$${data%.gcda}.gcno\" \"$$$$dir\" || exit 1; fi; done")),
			 &act);
		make_if_add_true_act(&make, if_gcda, act);
		make_cmd(&make,
			 MCMD(STRV("lcov -q -c -o $$@.tmp -d $(COV_PROFILE_DIR)/capture --include \"$(abspath $(DIR_PKG))/*\" "
				   "$(LCOV_IGNORE_UNUSED) --exclude \"*/test/*\" --exclude \"*/example/*\"")),
			 &act);
		make_if_add_true_act(&make, if_gcda, act);
		make_cmd(&make, MCMD(STRV("mv $$@.tmp $$@")), &act);
		make_if_add_true_act(&make, if_gcda, act);
		make_cmd(&make, MCMD(STRV("rm -rf $(COV_PROFILE_DIR)")), &act);
		make_rule_add_act(&make, def_lcov, act);
		make_if_add_true_act(&make, if_coverage, def_lcov);

		make_act_t package_cov;
		make_rule(&make, MRULE(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_$(CONFIG)/cov"))), 1, &package_cov);
		make_rule_add_depend(&make, package_cov, MRULE(MSTR(STRV("$(PN)_$(TN)_$(ARCH)_Coverage/cov"))));
		make_if_add_false_act(&make, if_coverage, package_cov);

		make_act_t def_rule_target;
		make_rule(&make, MRULE(MVAR(mvars[DIR_OUT_TST_FILE])), 1, &def_rule_target);
		make_rule_add_depend(&make, def_rule_target, MRULE(MSTR(STRV("$($(PN)_$(TN)_DRIVERS:%=$(DIR_OUT_DRV)%)"))));
		make_rule_add_depend(&make, def_rule_target, MRULE(MVAR(objs[PKGTST_OBJ].var)));
		make_rule_add_depend(&make, def_rule_target, MRULE(MSTR(STRV("$($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG)))"))));
		make_def_add_act(&make, def, def_rule_target);

		add_target_progress(&make, def_rule_target);
		make_cmd(&make, MCMD(STRV("@mkdir -pv $$(@D)")), &act);
		make_rule_add_act(&make, def_rule_target, act);
		make_cmd(&make,
			 MCMD(STRV("$(TCC_$(ARCH)) $(FLAGS_$(ARCH)) $(LDFLAGS) $(LDFLAGS_$(CONFIG)) -o $$@ $(PKGTST_OBJ) "
				   "$($(PN)_$(TN)_DRIVERS:%=$(DIR_OUT_DRV)%) $($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG)))")),
			 &act);
		make_rule_add_act(&make, def_rule_target, act);

		make_act_t def_rule_obj;
		make_rule(&make, MRULE(MSTR(STRV("$(DIR_OUT_INT_TST)%.o"))), 1, &def_rule_obj);
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$(DIR_PKG_TST)%.c"))));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MVAR(pkgfiles[PKGSRC_H].var)));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$($(PN)_$(TN)_HEADERS)"))));
		make_rule_add_depend(&make, def_rule_obj, MRULE(MSTR(STRV("$($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG)))"))));
		add_object_recipe(&make, def_rule_obj, TARGET_TYPE_TST, &buf);
		make_def_add_act(&make, def, def_rule_obj);

		make_empty(&make, &act);
		make_add_act(&make, root, act);

		make_def(&make, defines[TARGET_TYPE_TST].name, &def);
		make_add_act(&make, root, def);
		defines[TARGET_TYPE_TST].def = def;

		buf.len = 0;
		str_cat(&buf, STRV("$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _"));
		str_cat(&buf, defines[TARGET_TYPE_TST].name);
		str_cat(&buf, STRV(",$(a),$(c)))))"));

		make_cmd(&make, MCMD(STRVS(buf)), &act);
		make_def_add_act(&make, def, act);

		make_empty(&make, &act);
		make_add_act(&make, root, act);
	}

	if (proj->targets.cnt > 0) {
		make_act_t if_progress;
		make_ifeq(&make, MSTR(STRV("$(CBUILD_PROGRESS)")), MSTR(STRV("1")), &if_progress);
		make_add_act(&make, root, if_progress);
		make_var(&make, STRV("cbuild_progress"), MAKE_VAR_REF, &act);
		make_var_add_val(&make, act, MSTR(STRV("$(if $(cbuild_seen_$1),,$(eval cbuild_seen_$1 := 1)$(info CBUILD_TARGET $1))")));
		make_if_add_true_act(&make, if_progress, act);
		make_empty(&make, &act);
		make_add_act(&make, root, act);

		arr_t order = {0};
		arr_t deps  = {0};
		ret |= arr_init(&order, proj->targets.cnt, sizeof(uint), alloc) == NULL ||
		       arr_init(&deps, 1, sizeof(uint), alloc) == NULL || proj_graph_toposort_targets(proj, &order, alloc);

		i = 0;
		const uint *id;
		arr_foreach(&order, i, id)
		{
			const target_t *tgt = proj_get_target(proj, *id);
			const pkg_t *pkg    = proj_get_pkg(proj, tgt->pkg);

			strv_t name = proj_get_str(proj, tgt->strs + TGT_STR_NAME);
			path_init_s(&tmp, proj_get_str(proj, pkg->strs + PKG_STR_PATH), '/');
			buf.len = 0;
			str_cat(&buf, name);
			str_cat(&buf, STRV(".mk"));
			path_push_s(&tmp, STRVS(buf), '/');

			buf.len = 0;
			str_cat(&buf, STRV("$(DIR_BUILD)"));
			str_cat(&buf, STRVS(tmp));

			make_act_t inc;
			make_inc(&make, STRVS(buf), &inc);
			make_add_act(&make, root, inc);

			gen_pkg(proj, &vars, &make, drv->fs, *id, inc, protos_defs, exts_defs, defines, &deps, &buf, build_dir, alloc);
		}

		arr_free(&deps);
		arr_free(&order);

		make_empty(&make, &act);
		make_add_act(&make, root, act);
	}

	if (types[TARGET_TYPE_TST]) {
		make_act_t def;
		make_def(&make, STRV("_cov"), &def);
		make_add_act(&make, root, def);

		make_act_t def_phony;
		make_phony(&make, &def_phony);
		make_def_add_act(&make, def, def_phony);

		make_rule_add_depend(&make, def_phony, MRULE(MSTR(STRV("cov_$(ARCH)_$(CONFIG)"))));

		make_act_t if_coverage;
		make_ifeq(&make, MSTR(STRV("$(CONFIG)")), MSTR(STRV("Coverage")), &if_coverage);
		make_def_add_act(&make, def, if_coverage);

		make_act_t cov;
		make_rule(&make, MRULE(MSTR(STRV("cov_$(ARCH)_$(CONFIG)"))), 1, &cov);
		make_if_add_true_act(&make, if_coverage, cov);

		make_act_t if_gcda;
		make_ifneq(&make, MSTR(STRV("$(GCDA_$(ARCH)_$(CONFIG))")), MSTR(STRV_NULL), &if_gcda);
		make_rule_add_act(&make, cov, if_gcda);
		make_cmd(&make, MCMD(STRV("genhtml -q -o $(DIR_TMP_COV) $$^")), &act);
		make_if_add_true_act(&make, if_gcda, act);

		make_act_t if_open;
		make_ifeq(&make, MSTR(STRV("$(OPEN)")), MSTR(STRV("1")), &if_open);
		make_if_add_true_act(&make, if_gcda, if_open);
		make_cmd(&make, MCMD(STRV("$$(cbuild_run) open $(DIR_TMP_COV)index.html")), &act);
		make_if_add_true_act(&make, if_open, act);

		make_rule(&make, MRULE(MSTR(STRV("cov"))), 1, &cov);
		make_rule_add_depend(&make, cov, MRULE(MSTR(STRV("cov_$(ARCH)_$(CONFIG)"))));
		make_if_add_true_act(&make, if_coverage, cov);

		make_rule(&make, MRULE(MSTR(STRV("cov_$(ARCH)_$(CONFIG)"))), 1, &cov);
		make_rule_add_depend(&make, cov, MRULE(MSTR(STRV("cov_$(ARCH)_Coverage"))));
		make_if_add_false_act(&make, if_coverage, cov);

		make_empty(&make, &act);
		make_add_act(&make, root, act);

		make_cmd(&make, MCMD(STRV("$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _cov,$(a),$(c)))))")), &act);
		make_add_act(&make, root, act);

		make_empty(&make, &act);
		make_add_act(&make, root, act);
	}

	void *file;
	fs_open(drv->fs, STRVS(path), "w", &file);
	make_print(&make, root, DST_FS(drv->fs, file));
	fs_close(drv->fs, file);

	make_free(&make);

	str_free(&buf);

	return ret;
}

static gen_driver_t make = {
	.param = STRVT("M"),
	.desc  = "Make",
	.gen   = gen_make,
};

GEN_DRIVER(make, &make);
