#include "gen.h"

#include "coverage.h"
#include "gen_file.h"
#include "log.h"
#include "path.h"
#include "proj_graph.h"
#include "sanitizers.h"
#include "vars.h"

static void resolve_var(const vars_t *vars, strv_t var, const strv_t *values, str_t *buf)
{
	buf->len = 0;
	str_cat(buf, var);
	vars_replace(vars, buf, values);
}

static void resolve_dir(const proj_t *proj, const vars_t *vars, strv_t *values, target_type_t type, str_t *buf, path_t *resolved)
{
	buf->len = 0;
	str_cat(buf, proj_get_str(proj, proj->outdir));
	vars_replace(vars, buf, values);
	path_t tmp = {0};
	path_init(&tmp, STRVS(*buf));

	buf->len = 0;
	if (pathv_is_rel(STRVS(tmp))) {
		str_cat(buf, STRV("${DIR_PROJ}"));
	}
	str_cat(buf, STRVS(tmp));

	path_init_s(resolved, STRVS(*buf), '/');

	switch (type) {
	case TARGET_TYPE_EXE:
		path_push_s(resolved, STRV("bin"), '/');
		break;
	case TARGET_TYPE_LIB:
		path_push_s(resolved, STRV("lib"), '/');
		break;
	case TARGET_TYPE_TST:
		path_push_s(resolved, STRV("test"), '/');
		break;
	default:       // LCOV_EXCL_LINE
		break; // LCOV_EXCL_LINE
	}

	path_push_s(resolved, STRV(""), '/');
}

static void get_path(const proj_t *proj, uint id, path_t *path)
{
	path_init_s(path, proj_get_str(proj, id), '/');
	if (path->len > 0) {
		path_push_s(path, STRV(""), '/');
	}
}

static int gen_src(const proj_t *proj, fs_t *fs, void *f, const target_t *target)
{
	strv_t src = proj_get_str(proj, target->strs + TGT_STR_SRC);
	strv_t inc = proj_get_str(proj, target->strs + TGT_STR_INC);
	fs_writes(fs, f, STRV("file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}"));

	path_t tmp = {0};

	path_init_s(&tmp, src, '/');

	size_t src_len = tmp.len;
	path_push_s(&tmp, STRV("*.h"), '/');
	fs_writes(fs, f, STRVS(tmp));

	fs_writes(fs, f, STRV(" ${DIR_PKG}"));
	tmp.len = src_len;
	path_push_s(&tmp, STRV("*.c"), '/');
	fs_writes(fs, f, STRVS(tmp));

	if (inc.len > 0) {
		path_t tmp_inc = {0};
		path_init_s(&tmp_inc, inc, '/');
		fs_writes(fs, f, STRV(" ${DIR_PKG}"));
		path_push_s(&tmp_inc, STRV("*.h"), '/');
		fs_writes(fs, f, STRVS(tmp_inc));
	}

	fs_writes(fs, f, STRV(")\n"));

	fs_writes(fs, f, STRV("list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \""));
	tmp.len = src_len;
	path_push_s(&tmp, STRV("(windows|linux)/.*"), '/');
	fs_writes(fs, f, STRVS(tmp));
	fs_writes(fs, f, STRV("\\\\.c$\")\n"));

	fs_writes(fs, f, STRV("file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}"));
	tmp.len = src_len;
	path_push_s(&tmp, STRV("${system}/*.c"), '/');
	fs_writes(fs, f, STRVS(tmp));
	fs_writes(fs, f, STRV(")\n"));

	fs_writes(fs, f, STRV("list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"));

	return 0;
}

static void gen_tgt_name(const proj_t *proj, fs_t *fs, void *f, uint target_id)
{
	const target_t *target = proj_get_target(proj, target_id);
	const pkg_t *pkg       = proj_get_pkg(proj, target->pkg);

	fs_writes(fs, f, proj_get_str(proj, pkg->strs + PKG_STR_NAME));
	fs_writes(fs, f, STRV("_"));
	fs_writes(fs, f, proj_get_str(proj, target->strs + TGT_STR_NAME));
}

static int gen_tgt_links(const proj_t *proj, fs_t *fs, void *f, uint target_id, strv_t scope, int transitive, int drivers, alloc_t alloc)
{
	const target_t *target = proj_get_target(proj, target_id);
	if (target == NULL || !target->has_deps) {
		return 0;
	}

	arr_t deps = {0};
	if (transitive && arr_init(&deps, 1, sizeof(uint), alloc) == NULL) {
		log_error("cbuild", "gen_cmake", NULL, "failed to initialize dependencies");
		return 1;
	}

	int ret = 0;
	if (transitive) {
		ret = proj_graph_transitive_deps(proj, target_id, &deps, alloc);
	}

	int link_header	  = 0;
	int source_header = 0;
	int inc_header	  = 0;
	int has_drivers	  = 0;

	if (!ret) {
		if (transitive) {
			uint i = 0;
			const uint *dep_target_id;
			arr_foreach(&deps, i, dep_target_id)
			{
				const target_t *dtarget = proj_get_target(proj, *dep_target_id);
				if (dtarget->type == TARGET_TYPE_DRV) {
					has_drivers = 1;
					break;
				}
			}
		}

		if (transitive && has_drivers) {
			uint i = 0;
			const uint *dep_target_id;
			arr_foreach(&deps, i, dep_target_id)
			{
				const target_t *dtarget = proj_get_target(proj, *dep_target_id);
				if (dtarget->type == TARGET_TYPE_DRV) {
					continue;
				}

				if (!link_header) {
					fs_writes(fs, f, STRV("target_link_libraries(${PN}_${TN} "));
					fs_writes(fs, f, scope);
					link_header = 1;
				}
				fs_writes(fs, f, STRV(" "));
				gen_tgt_name(proj, fs, f, *dep_target_id);
			}

			if (link_header) {
				fs_writes(fs, f, STRV(")\n"));
				link_header = 0;
			}

			if (drivers) {
				i = 0;
				arr_foreach(&deps, i, dep_target_id)
				{
					const target_t *dtarget = proj_get_target(proj, *dep_target_id);
					if (dtarget->type != TARGET_TYPE_DRV) {
						continue;
					}

					if (!source_header) {
						fs_writes(fs, f, STRV("target_sources(${PN}_${TN} PRIVATE"));
						source_header = 1;
					}
					fs_writes(fs, f, STRV(" $<TARGET_OBJECTS:"));
					gen_tgt_name(proj, fs, f, *dep_target_id);
					fs_writes(fs, f, STRV(">"));
				}

				if (source_header) {
					fs_writes(fs, f, STRV(")\n"));
					source_header = 0;
				}

				i = 0;
				arr_foreach(&deps, i, dep_target_id)
				{
					const target_t *dtarget = proj_get_target(proj, *dep_target_id);
					if (dtarget->type != TARGET_TYPE_DRV) {
						continue;
					}
					strv_t inc = proj_get_str(proj, dtarget->strs + TGT_STR_INC);
					if (inc.len == 0) {
						continue;
					}

					if (!inc_header) {
						fs_writes(fs, f, STRV("target_include_directories(${PN}_${TN} PRIVATE"));
						inc_header = 1;
					}
					fs_writes(fs, f, STRV(" $<TARGET_PROPERTY:"));
					gen_tgt_name(proj, fs, f, *dep_target_id);
					fs_writes(fs, f, STRV(",INTERFACE_INCLUDE_DIRECTORIES>"));
				}
			}
		} else {
			const list_node_t *dep_target_id;
			list_node_t j = target->deps;
			list_foreach(&proj->deps, j, dep_target_id)
			{
				if (!link_header) {
					fs_writes(fs, f, STRV("target_link_libraries(${PN}_${TN} "));
					fs_writes(fs, f, scope);
					link_header = 1;
				}
				fs_writes(fs, f, STRV(" "));
				gen_tgt_name(proj, fs, f, *dep_target_id);
			}
		}
	}

	if (link_header) {
		fs_writes(fs, f, STRV(")\n"));
	}
	if (inc_header) {
		fs_writes(fs, f, STRV(")\n"));
	}

	arr_free(&deps);
	return ret;
}

static int gen_tgt(const proj_t *proj, const vars_t *vars, fs_t *fs, void *f, const pkg_t *pkg, uint target_id, str_t *buf, alloc_t alloc)
{
	const target_t *target	   = proj_get_target(proj, target_id);
	strv_t svalues[__VARS_CNT] = {
		[ARCH]	 = STRVT("${ARCH}"),
		[CONFIG] = STRVT("${CONFIG}"),
	};

	fs_writes(fs, f, STRV("set(TN \""));
	strv_t name = proj_get_str(proj, target->strs + TGT_STR_NAME);
	if (name.len > 0) {
		fs_writes(fs, f, name);
	}
	fs_writes(fs, f, STRV("\")\n"));

	for (int i = 0; i < __VARS_CNT; i++) {
		if (!(vars->vars[i].deps & (1 << TN))) {
			continue;
		}

		strv_t val = vars->vars[i].val;
		switch (i) {
		case TGT_SRC: {
			if (target->type != TARGET_TYPE_EXT) {
				continue;
			}
			val = STRV("${DIR_TMP_EXT_PKG_SRC_ROOT}");
			break;
		}
		case TGT_BUILD: {
			if (target->type != TARGET_TYPE_EXT) {
				continue;
			}
			val = STRV("${DIR_TMP_EXT_PKG_BUILD}");
			break;
		}
		case TGT_OUT: {
			strv_t out = proj_get_str(proj, target->strs + TGT_STR_OUT);
			if (out.len > 0) {
				resolve_var(vars, out, svalues, buf);
				val = STRVS(*buf);
			} else {
				switch (target->type) {
				case TARGET_TYPE_EXE:
					val = STRV("${DIR_OUT_BIN}");
					break;
				case TARGET_TYPE_LIB:
					val = STRV("${DIR_OUT_LIB}");
					break;
				case TARGET_TYPE_EXT:
					val = STRV("${DIR_OUT_EXT}");
					break;
				case TARGET_TYPE_TST:
					val = STRV("${DIR_OUT_TST}");
					break;
				default:
					val = STRV_NULL;
					break;
				}
			}
			break;
		}
		case TGT_PREP: {
			if (target->type != TARGET_TYPE_EXT) {
				continue;
			}
			strv_t prep = proj_get_str(proj, target->strs + TGT_STR_PREP);
			resolve_var(vars, prep, svalues, buf);
			val = STRVS(*buf);
			break;
		}
		case TGT_CONF: {
			if (target->type != TARGET_TYPE_EXT) {
				continue;
			}
			strv_t conf = proj_get_str(proj, target->strs + TGT_STR_CONF);
			resolve_var(vars, conf, svalues, buf);
			val = STRVS(*buf);
			break;
		}
		case TGT_COMP: {
			if (target->type != TARGET_TYPE_EXT) {
				continue;
			}
			strv_t comp = proj_get_str(proj, target->strs + TGT_STR_COMP);
			resolve_var(vars, comp, svalues, buf);
			val = STRVS(*buf);
			break;
		}
		case TGT_INST: {
			if (target->type != TARGET_TYPE_EXT) {
				continue;
			}
			strv_t inst = proj_get_str(proj, target->strs + TGT_STR_INST);
			resolve_var(vars, inst, svalues, buf);
			val = STRVS(*buf);
			break;
		}
		case TGT_TGT: {
			if (target->type != TARGET_TYPE_EXT) {
				continue;
			}
			strv_t tgt = proj_get_str(proj, target->strs + TGT_STR_TGT);
			resolve_var(vars, tgt, svalues, buf);
			val = STRVS(*buf);
			break;
		}
		case DIR_OUT_LIB_FILE:
			if (target->type != TARGET_TYPE_LIB) {
				continue;
			}
			break;
		case DIR_OUT_BIN_FILE:
			if (target->type != TARGET_TYPE_EXE) {
				continue;
			}
			break;
		case DIR_OUT_TST_FILE:
			if (target->type != TARGET_TYPE_TST) {
				continue;
			}
			break;
		case DIR_OUT_EXT_PKG:
		case DIR_OUT_EXT_FILE:
			if (target->type != TARGET_TYPE_EXT) {
				continue;
			}
			break;
		default:       // LCOV_EXCL_LINE
			break; // LCOV_EXCL_LINE
		}

		if (val.data == NULL) {
			continue; // LCOV_EXCL_LINE
		}

		buf->len = 0;
		str_cat(buf, val);

		var_convert(buf, '{', '}', '{', '}');

		fs_writes(fs, f, STRV("set("));
		fs_writes(fs, f, vars->vars[i].name);
		fs_writes(fs, f, STRV(" "));
		if (buf->len > 0) {
			fs_writes(fs, f, STRVS(*buf));
		}
		fs_writes(fs, f, STRV(")\n"));
	}
	fs_writes(fs, f, STRV("\n"));

	strv_t inc = proj_get_str(proj, target->strs + TGT_STR_INC);
	int ret	   = 0;

	switch (target->type) {
	case TARGET_TYPE_EXE: {
		gen_src(proj, fs, f, target);

		fs_writes(fs, f, STRV("add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"));
		if (target->has_incs_priv) {
			fs_writes(fs, f, STRV("target_include_directories(${PN}_${TN} PRIVATE"));
			const uint *inc_id;
			list_node_t j = target->incs_priv;
			list_foreach(&proj->lists, j, inc_id)
			{
				strv_t inc = proj_get_str(proj, *inc_id);
				fs_writes(fs, f, STRV(" ${DIR_PKG}"));
				fs_writes(fs, f, inc);
			}
			fs_writes(fs, f, STRV(")\n"));
		}

		ret |= gen_tgt_links(proj, fs, f, target_id, STRV("PRIVATE"), 1, 1, alloc);
		break;
	}
	case TARGET_TYPE_LIB: {
		gen_src(proj, fs, f, target);

		fs_writes(fs, f, STRV("add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"));
		if (inc.len > 0 || target->has_incs_priv) {
			fs_writes(fs, f, STRV("target_include_directories(${PN}_${TN}"));
			if (inc.len > 0) {
				fs_writes(fs, f, STRV(" PUBLIC ${DIR_PKG}"));
				fs_writes(fs, f, inc);
			}
			if (target->has_incs_priv) {
				fs_writes(fs, f, STRV(" PRIVATE"));
				const uint *inc_id;
				list_node_t j = target->incs_priv;
				list_foreach(&proj->lists, j, inc_id)
				{
					strv_t inc = proj_get_str(proj, *inc_id);
					fs_writes(fs, f, STRV(" ${DIR_PKG}"));
					fs_writes(fs, f, inc);
				}
			}
			fs_writes(fs, f, STRV(")\n"));
		}

		ret |= gen_tgt_links(proj, fs, f, target_id, STRV("PUBLIC"), 0, 0, alloc);
		break;
	}
	case TARGET_TYPE_DRV: {
		gen_src(proj, fs, f, target);

		fs_writes(fs, f, STRV("add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"));
		if (inc.len > 0 || target->has_incs_priv) {
			fs_writes(fs, f, STRV("target_include_directories(${PN}_${TN}"));
			if (inc.len > 0) {
				fs_writes(fs, f, STRV(" PUBLIC ${DIR_PKG}"));
				fs_writes(fs, f, inc);
			}
			if (target->has_incs_priv) {
				fs_writes(fs, f, STRV(" PRIVATE"));
				const uint *inc_id;
				list_node_t j = target->incs_priv;
				list_foreach(&proj->lists, j, inc_id)
				{
					strv_t inc = proj_get_str(proj, *inc_id);
					fs_writes(fs, f, STRV(" ${DIR_PKG}"));
					fs_writes(fs, f, inc);
				}
			}
			fs_writes(fs, f, STRV(")\n"));
		}

		ret |= gen_tgt_links(proj, fs, f, target_id, STRV("PUBLIC"), 0, 0, alloc);
		break;
	}
	case TARGET_TYPE_EXT: {
		fs_writes(fs,
			  f,
			  STRV("file(MAKE_DIRECTORY \"${DIR_TMP_DL}\")\n"
			       "if(is_multi_config)\n"
			       "\tforeach(config IN LISTS CMAKE_CONFIGURATION_TYPES)\n"
			       "\t\tstring(REPLACE \"$<CONFIG>\" \"${config}\" build_dir \"${TGT_BUILD}\")\n"
			       "\t\tfile(MAKE_DIRECTORY \"${build_dir}\")\n"
			       "\tendforeach()\n"
			       "else()\n"
			       "\tfile(MAKE_DIRECTORY \"${TGT_BUILD}\")\n"
			       "endif()\n"));

		strv_t uri = proj_get_str(proj, pkg->strs + PKG_STR_URI);
		if (uri.len > 0) {
			fs_writes(fs,
				  f,
				  STRV("if(NOT EXISTS ${DIR_TMP_DL}${PKG_URI_FILE})\n"
				       "\tfile(DOWNLOAD ${PKG_URI} ${DIR_TMP_DL}${PKG_URI_FILE}\n"
				       "\t\tSHOW_PROGRESS\n"
				       ")\n"
				       "endif()\n"
				       "file(ARCHIVE_EXTRACT INPUT \"${DIR_TMP_DL}${PKG_URI_FILE}\" DESTINATION "
				       "\"${DIR_TMP_EXT_PKG_SRC}\")\n"));
		}

		fs_writes(fs, f, STRV("add_custom_target(${PN}_${TN}_build\n\tALL\n"));
		if (proj_get_str(proj, target->strs + TGT_STR_TGT).len > 0) {
			fs_writes(fs, f, STRV("\tBYPRODUCTS \"${DIR_OUT_EXT_FILE}\"\n"));
		}

		fs_writes(fs,
			  f,
			  STRV("\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
			       "\tCOMMAND ${TGT_PREP}\n"
			       "\tCOMMAND ${TGT_CONF}\n"
			       "\tCOMMAND ${TGT_COMP}\n"
			       "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
			       "\tCOMMAND ${TGT_INST}\n"
			       "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
			       ")\n"));

		if (target->has_deps) {
			int header = 0;
			const list_node_t *dep_target_id;
			list_node_t j = target->deps;
			list_foreach(&proj->deps, j, dep_target_id)
			{
				const target_t *dtarget = list_get(&proj->targets, *dep_target_id);
				const pkg_t *dpkg	= proj_get_pkg(proj, dtarget->pkg);
				if (dtarget->type == TARGET_TYPE_LIB ||
				    (dtarget->type == TARGET_TYPE_EXT && dtarget->out_type == TARGET_TGT_TYPE_LIB)) {
					continue;
				}

				if (header == 0) {
					fs_writes(fs, f, STRV("add_dependencies(${PN}_${TN}_build"));
					header = 1;
				}
				fs_writes(fs, f, STRV(" "));
				fs_writes(fs, f, proj_get_str(proj, dpkg->strs + PKG_STR_NAME));
				fs_writes(fs, f, STRV("_"));
				fs_writes(fs, f, proj_get_str(proj, dtarget->strs + TGT_STR_NAME));
			}
			if (header) {
				fs_writes(fs, f, STRV(")\n"));
			}
		}

		switch (target->out_type) {
		case TARGET_TGT_TYPE_LIB:
			fs_writes(fs, f, STRV("add_library(${PN}_${TN} STATIC IMPORTED)\n"));
			break;
		case TARGET_TGT_TYPE_EXE:
			fs_writes(fs, f, STRV("add_executable(${PN}_${TN} IMPORTED)\n"));
			break;
		default:
			break;
		}

		fs_writes(fs, f, STRV("add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"));

		if (target->has_deps) {
			int header = 0;
			const list_node_t *dep_target_id;
			list_node_t j = target->deps;
			list_foreach(&proj->deps, j, dep_target_id)
			{
				const target_t *dtarget = list_get(&proj->targets, *dep_target_id);
				const pkg_t *dpkg	= proj_get_pkg(proj, dtarget->pkg);
				if (dtarget->type == TARGET_TYPE_LIB ||
				    (dtarget->type == TARGET_TYPE_EXT && dtarget->out_type == TARGET_TGT_TYPE_LIB)) {
					if (header == 0) {
						fs_writes(fs, f, STRV("target_link_libraries(${PN}_${TN} INTERFACE"));
						header = 1;
					}
					fs_writes(fs, f, STRV(" "));
					fs_writes(fs, f, proj_get_str(proj, dpkg->strs + PKG_STR_NAME));
					fs_writes(fs, f, STRV("_"));
					fs_writes(fs, f, proj_get_str(proj, dtarget->strs + TGT_STR_NAME));
				}
			}
			if (header) {
				fs_writes(fs, f, STRV(")\n"));
			}
		}

		break;
	}
	case TARGET_TYPE_TST: {
		gen_src(proj, fs, f, target);

		fs_writes(fs, f, STRV("add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"));

		if (target->has_incs_priv) {
			fs_writes(fs, f, STRV("target_include_directories(${PN}_${TN} PRIVATE"));
			const uint *inc_id;
			list_node_t j = target->incs_priv;
			list_foreach(&proj->lists, j, inc_id)
			{
				strv_t inc = proj_get_str(proj, *inc_id);
				fs_writes(fs, f, STRV(" ${DIR_PKG}"));
				fs_writes(fs, f, inc);
			}
			fs_writes(fs, f, STRV(")\n"));
		}

		ret |= gen_tgt_links(proj, fs, f, target_id, STRV("PRIVATE"), 1, 1, alloc);

		fs_writes(fs,
			  f,
			  STRV("list(APPEND test_dependencies ${PN}_${TN})\n"
			       "string(APPEND coverage_tests \"$<TARGET_FILE:${PN}_${TN}>\\n\")\n"
			       "string(APPEND cbuild_tests \"cbuild_add_test([=[${PN}_${TN}]=] [=[$<TARGET_FILE:${PN}_${TN}>]=])\\n\")\n"));
		break;
	}
	default:
		break;
	}

	if (target->type == TARGET_TYPE_EXE || target->type == TARGET_TYPE_LIB || target->type == TARGET_TYPE_DRV) {
		fs_writes(fs, f, STRV("target_compile_options(${PN}_${TN} PRIVATE \"$<$<CONFIG:Coverage>:--coverage>\")\n"));
	}

	if (target->type == TARGET_TYPE_EXE || target->type == TARGET_TYPE_LIB || target->type == TARGET_TYPE_TST) {
		fs_writes(fs,
			  f,
			  STRV("add_custom_command(TARGET ${PN}_${TN} PRE_LINK\n"
			       "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\" VERBATIM)\n"));
	}

	if (target->type == TARGET_TYPE_EXT) {
		fs_writes(fs,
			  f,
			  STRV("if(is_multi_config)\n"
			       "\tforeach(config IN LISTS CMAKE_CONFIGURATION_TYPES)\n"
			       "\t\tstring(TOUPPER \"${config}\" config_upper)\n"
			       "\t\tstring(REPLACE \"$<CONFIG>\" \"${config}\" location \"${DIR_OUT_EXT_FILE}\")\n"
			       "\t\tset_property(TARGET ${PN}_${TN} PROPERTY IMPORTED_LOCATION_${config_upper} \"${location}\")\n"
			       "\tendforeach()\n"
			       "else()\n"
			       "\tset_property(TARGET ${PN}_${TN} PROPERTY IMPORTED_LOCATION \"${DIR_OUT_EXT_FILE}\")\n"
			       "endif()\n"));
	}

	fs_writes(fs, f, STRV("set_target_properties(${PN}_${TN} PROPERTIES\n"));

	if (target->type == TARGET_TYPE_EXT && target->out_type == TARGET_TGT_TYPE_LIB && inc.len > 0) {
		fs_writes(fs, f, STRV("\tINTERFACE_INCLUDE_DIRECTORIES ${DIR_TMP_EXT_PKG_SRC_ROOT}"));
		fs_writes(fs, f, inc);
		fs_writes(fs, f, STRV("\n"));
	}

	fs_writes(fs, f, STRV("\tOUTPUT_NAME \"${PN}\"\n"));

	if (target->type == TARGET_TYPE_EXE || target->type == TARGET_TYPE_TST || target->type == TARGET_TYPE_LIB) {
		path_t outdir = {0};
		resolve_dir(proj, vars, svalues, target->type, buf, &outdir);
		fs_writes(
			fs, f, target->type == TARGET_TYPE_LIB ? STRV("\tARCHIVE_OUTPUT_DIRECTORY ") : STRV("\tRUNTIME_OUTPUT_DIRECTORY "));
		fs_writes(fs, f, STRVS(outdir));
		fs_writes(fs, f, STRV("\n"));
	}

	if (target->type == TARGET_TYPE_LIB) {
		fs_writes(fs, f, STRV("\tPREFIX \"\"\n"));
	}

	fs_writes(fs, f, STRV(")\n"));

	return ret;
}

static int gen_pkg(const proj_t *proj, const vars_t *vars, fs_t *fs, uint id, strv_t build_dir, alloc_t alloc)
{
	const pkg_t *pkg = proj_get_pkg(proj, id);

	path_t path = {0};
	path_t tmp  = {0};

	path_init_s(&path, build_dir, '/');
	get_path(proj, pkg->strs + PKG_STR_PATH, &tmp);
	if (tmp.len > 0) {
		fs_mkpath(fs, STRVS(path), STRVS(tmp));
	}
	path_push(&path, STRVS(tmp));
	path_push(&path, STRV("pkg.cmake"));

	log_info("cbuild", "gen_make", NULL, "generating package: '%.*s'", path.len, path.data);

	void *f;
	fs_open(fs, STRVS(path), "w", &f);

	str_t buf = strz(64);
	int ret	  = 0;

	fs_writes(fs, f, STRV("set(PN \""));
	strv_t name = proj_get_str(proj, pkg->strs + PKG_STR_NAME);
	if (name.len > 0) {
		fs_writes(fs, f, name);
	}
	fs_writes(fs, f, STRV("\")\n"));

	fs_writes(fs, f, STRV("set(${PN}_DIR \""));
	if (tmp.len > 0) {
		fs_writes(fs, f, STRVS(tmp));
	}
	fs_writes(fs, f, STRV("\")\n"));

	strv_t uri = proj_get_str(proj, pkg->strs + PKG_STR_URI);
	if (uri.len > 0) {
		fs_writes(fs, f, STRV("set(${PN}_URI "));
		fs_writes(fs, f, uri);
		fs_writes(fs, f, STRV(")\n"));

		strv_t uri_file = proj_get_str(proj, pkg->strs + PKG_STR_URI_FILE);
		fs_writes(fs, f, STRV("set(${PN}_URI_FILE "));
		fs_writes(fs, f, uri_file);
		fs_writes(fs, f, STRV(")\n"));

		strv_t uri_name = proj_get_str(proj, pkg->strs + PKG_STR_URI_NAME);
		strv_t uri_ver	= proj_get_str(proj, pkg->strs + PKG_STR_URI_VER);
		fs_writes(fs, f, STRV("set(${PN}_URI_NAME "));
		fs_writes(fs, f, uri_name);
		if (uri_ver.len > 0) {
			fs_writes(fs, f, STRV("-"));
			fs_writes(fs, f, uri_ver);
		}
		fs_writes(fs, f, STRV(")\n"));

		get_path(proj, pkg->strs + PKG_STR_URI_DIR, &tmp);
		if (tmp.len > 0) {
			fs_writes(fs, f, STRV("set(${PN}_URI_ROOT "));
			fs_writes(fs, f, STRVS(tmp));
			fs_writes(fs, f, STRV(")\n"));
		}
	}

	for (int i = 0; i < __VARS_CNT; i++) {
		strv_t val = vars->vars[i].val;
		switch (i) {
		case DIR_PKG:
			get_path(proj, pkg->strs + PKG_STR_SOURCE_DIR, &tmp);
			if (tmp.len) {
				fs_writes(fs, f, STRV("set(DIR_PKG \""));
				fs_writes(fs, f, STRVS(tmp));
				fs_writes(fs, f, STRV("\")\n"));
				continue;
			}
			break;
		case PKG_URI:
		case PKG_URI_FILE:
		case PKG_URI_NAME:
		case PKG_URI_ROOT:
		case DIR_TMP_EXT_PKG:
		case DIR_TMP_EXT_PKG_SRC:
		case DIR_TMP_EXT_PKG_SRC_ROOT:
		case DIR_TMP_EXT_PKG_BUILD:
			if (uri.len == 0) {
				continue;
			}
			break;
		case DIR_PKG_DRV:
		case DIR_PKG_DRV_C:
		case DIR_OUT_DRV_PKG:
		case DIR_PKG_SRC:
		case DIR_PKG_INC:
		case DIR_PKG_TST:
		case DIR_OUT_INT_SRC:
		case DIR_OUT_INT_TST:
		case PN_DRIVERS:
			continue;
		default:
			if ((vars->vars[i].deps & ((1 << PN) | (1 << TN))) != (1 << PN)) {
				continue;
			}
			break;
		}

		if (val.data == NULL) {
			continue; // LCOV_EXCL_LINE
		}

		buf.len = 0;
		str_cat(&buf, val);

		var_convert(&buf, '{', '}', '{', '}');

		fs_writes(fs, f, STRV("set("));
		fs_writes(fs, f, vars->vars[i].name);
		fs_writes(fs, f, STRV(" "));
		if (buf.len > 0) {
			fs_writes(fs, f, STRVS(buf));
		}
		fs_writes(fs, f, STRV(")\n"));
	}

	fs_writes(fs, f, STRV("\n"));

	if (pkg->has_targets) {
		const target_t *target;
		list_node_t i = pkg->targets;
		list_foreach(&proj->targets, i, target)
		{
			ret |= gen_tgt(proj, vars, fs, f, pkg, i, &buf, alloc);
		}
	}

	str_free(&buf);
	fs_close(fs, f);

	return ret;
}

static const strv_t compile_commands =
	STRVT("if(CMAKE_SCRIPT_MODE_FILE)\n"
	      "\tcmake_minimum_required(VERSION 3.10)\n"
	      "\tif(configs AND DEFINED ENV{CBUILD_CONFIGS} AND NOT coverage)\n"
	      "\t\tseparate_arguments(configs UNIX_COMMAND \"$ENV{CBUILD_CONFIGS}\")\n"
	      "\tendif()\n"
	      "\t# Parsing a multi-config export is expensive. Reuse an unchanged merge.\n"
	      "\tset(inputs \"${configs}\")\n"
	      "\tforeach(dir IN LISTS directories)\n"
	      "\t\tset(path \"${dir}/compile_commands.json\")\n"
	      "\t\tif(EXISTS \"${path}\")\n"
	      "\t\t\tlist(APPEND databases \"${path}\")\n"
	      "\t\t\tfile(SHA256 \"${path}\" digest)\n"
	      "\t\t\tstring(APPEND inputs \":${digest}\")\n"
	      "\t\tendif()\n"
	      "\tendforeach()\n"
	      "\tset(stamp \"${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/cbuild-commands.sha256\")\n"
	      "\tif(EXISTS \"${destination}\")\n"
	      "\t\tfile(SHA256 \"${destination}\" previous)\n"
	      "\t\tif(EXISTS \"${stamp}\")\n"
	      "\t\t\tfile(READ \"${stamp}\" saved)\n"
	      "\t\t\tif(saved STREQUAL \"${inputs}:${previous}\")\n"
	      "\t\t\t\treturn()\n"
	      "\t\t\tendif()\n"
	      "\t\tendif()\n"
	      "\tendif()\n"
	      "\n"
	      "\t# Each leaf exports a JSON array with its own working directory.\n"
	      "\tset(commands \"\")\n"
	      "\tforeach(path IN LISTS databases)\n"
	      "\t\tfile(READ \"${path}\" entries)\n"
	      "\t\tstring(STRIP \"${entries}\" entries)\n"
	      "\t\tif(NOT entries MATCHES \"^\\\\[.*\\\\]$\")\n"
	      "\t\t\tmessage(FATAL_ERROR \"Invalid compilation database: ${path}\")\n"
	      "\t\tendif()\n"
	      "\t\tif(configs)\n"
	      "\t\t\t# Ninja Multi-Config exports all configurations in one array.\n"
	      "\t\t\tforeach(config IN LISTS configs)\n"
	      "\t\t\t\tset(entries_${config} \"\")\n"
	      "\t\t\tendforeach()\n"
	      "\t\t\tstring(JSON count LENGTH \"${entries}\")\n"
	      "\t\t\tset(i 0)\n"
	      "\t\t\twhile(i LESS count)\n"
	      "\t\t\t\tstring(JSON entry GET \"${entries}\" ${i})\n"
	      "\t\t\t\tstring(JSON command GET \"${entry}\" command)\n"
	      "\t\t\t\tif(command MATCHES \"CMAKE_INTDIR=\\\\\\\\?\\\"([^\\\\\\\\\\\"]+)\")\n"
	      "\t\t\t\t\tset(config \"${CMAKE_MATCH_1}\")\n"
	      "\t\t\t\t\tif(config IN_LIST configs)\n"
	      "\t\t\t\t\t\tstring(APPEND entries_${config} \",\\n${entry}\")\n"
	      "\t\t\t\t\tendif()\n"
	      "\t\t\t\telse()\n"
	      "\t\t\t\t\tmessage(FATAL_ERROR \"Missing Ninja configuration in ${command}\")\n"
	      "\t\t\t\tendif()\n"
	      "\t\t\t\tmath(EXPR i \"${i} + 1\")\n"
	      "\t\t\tendwhile()\n"
	      "\t\t\tforeach(config IN LISTS configs)\n"
	      "\t\t\t\tstring(APPEND commands \"${entries_${config}}\")\n"
	      "\t\t\tendforeach()\n"
	      "\t\telse()\n"
	      "\t\t\tstring(LENGTH \"${entries}\" size)\n"
	      "\t\t\tmath(EXPR size \"${size} - 2\")\n"
	      "\t\t\tstring(SUBSTRING \"${entries}\" 1 ${size} entries)\n"
	      "\t\t\tstring(STRIP \"${entries}\" entries)\n"
	      "\t\t\tif(NOT entries STREQUAL \"\")\n"
	      "\t\t\t\tstring(APPEND commands \",\\n${entries}\")\n"
	      "\t\t\tendif()\n"
	      "\t\tendif()\n"
	      "\tendforeach()\n"
	      "\tif(NOT commands STREQUAL \"\")\n"
	      "\t\tstring(SUBSTRING \"${commands}\" 2 -1 commands)\n"
	      "\tendif()\n"
	      "\tset(database \"[\\n${commands}\\n]\\n\")\n"
	      "\tstring(SHA256 digest \"${database}\")\n"
	      "\tif(NOT digest STREQUAL previous)\n"
	      "\t\tstring(RANDOM suffix)\n"
	      "\t\tfile(WRITE \"${destination}.${suffix}\" \"${database}\")\n"
	      "\t\tfile(RENAME \"${destination}.${suffix}\" \"${destination}\")\n"
	      "\tendif()\n"
	      "\tfile(WRITE \"${stamp}\" \"${inputs}:${digest}\")\n"
	      "\treturn()\n"
	      "endif()\n"
	      "\n"
	      "if(CMAKE_GENERATOR MATCHES \"Makefiles|Ninja\")\n"
	      "\tset(CMAKE_EXPORT_COMPILE_COMMANDS ON)\n"
	      "endif()\n"
	      "\n"
	      "function(cbuild_compile_commands target)\n"
	      "\tif(NOT CMAKE_GENERATOR MATCHES \"Makefiles|Ninja\")\n"
	      "\t\treturn()\n"
	      "\tendif()\n"
	      "\tif(is_multi_config)\n"
	      "\t\tif(CMAKE_VERSION VERSION_LESS 3.19)\n"
	      "\t\t\treturn()\n"
	      "\t\tendif()\n"
	      "\t\tset(configs \"${CONFIGS}\")\n"
	      "\t\tif(target STREQUAL \"cov\")\n"
	      "\t\t\tset(coverage ON)\n"
	      "\t\t\tset(configs Coverage)\n"
	      "\t\tendif()\n"
	      "\tendif()\n"
	      "\tadd_custom_command(TARGET ${target} POST_BUILD\n"
	      "\t\tCOMMAND ${CMAKE_COMMAND} \"-Ddestination=${DIR_PROJ}compile_commands.json\"\n"
	      "\t\t\t\"-Ddirectories=${ARGN}\" \"-Dconfigs=${configs}\" \"-Dcoverage=${coverage}\"\n"
	      "\t\t\t-P \"${CMAKE_SOURCE_DIR}/compile_commands.cmake\"\n"
	      "\t\tVERBATIM\n"
	      "\t)\n"
	      "endfunction()\n");

static int gen_cmake(const gen_driver_t *drv, const proj_t *proj, strv_t proj_dir, strv_t build_dir)
{
	if (drv == NULL || proj == NULL) {
		return 1;
	}

	int ret = 0;

	path_t path = {0};
	path_init(&path, build_dir);
	path_push(&path, STRV("CMakeLists.txt"));

	log_info("cbuild", "gen_make", NULL, "generating project: '%.*s'", path.len, path.data);

	vars_t vars = {0};
	vars_init(&vars);
	alloc_t alloc = drv->alloc;

	void *f;
	fs_open(drv->fs, STRVS(path), "w", &f);

	fs_writes(drv->fs, f, STRV("cmake_minimum_required(VERSION 3.10)\n\n"));

	fs_writes(drv->fs, f, STRV("project("));
	strv_t proj_name = proj_get_str(proj, proj->name);
	if (proj_name.len > 0) {
		fs_writes(drv->fs, f, proj_name);
	}
	fs_writes(drv->fs, f, STRV(" LANGUAGES C)\n\n"));

	fs_writes(drv->fs, f, STRV("option(OPEN \"Open HTML coverage report\" OFF)\n\n"));

	fs_writes(drv->fs,
		  f,
		  STRV("set(ARCHS \"host\" CACHE STRING \"List of architectures to build\")\n"
		       "list(LENGTH ARCHS _arch_count)\n"
		       "set(CONFIGS \"Debug\" CACHE STRING \"List of configurations to build\")\n"
		       "list(LENGTH CONFIGS _config_count)\n"
		       "get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)\n"
		       "string(TOLOWER \"${CMAKE_SYSTEM_NAME}\" system)\n"
		       "\n"
		       "if(WIN32)\n"
		       "\tset(EXT_LIB .lib)\n"
		       "\tset(EXT_EXE .exe)\n"
		       "else()\n"
		       "\tset(EXT_LIB .a)\n"
		       "\tset(EXT_EXE )\n"
		       "endif()\n"
		       "\n"));

	path_t tmp = {0};
	str_t buf  = strz(16);

	for (int i = 0; i < __VARS_CNT; i++) {
		if (vars.vars[i].deps & ((1 << ARCH) | (1 << CONFIG) | (1 << PN) | (1 << TN))) {
			continue;
		}

		strv_t val = vars.vars[i].val;
		switch (i) {
		case CONFIG: {
			fs_writes(drv->fs, f, STRV("if(is_multi_config)\n"));
			fs_writes(drv->fs, f, STRV("\tset("));
			fs_writes(drv->fs, f, vars.vars[i].name);
			fs_writes(drv->fs, f, STRV(" $<CONFIG>)\n"));
			fs_writes(drv->fs, f, STRV("else()\n"));
			fs_writes(drv->fs, f, STRV("\tset("));
			fs_writes(drv->fs, f, vars.vars[i].name);
			fs_writes(drv->fs, f, STRV(" ${CMAKE_BUILD_TYPE})\n"));
			fs_writes(drv->fs, f, STRV("endif()\n"));
			break;
		}
		case CP: {
			val = STRV("${CMAKE_COMMAND} -E copy");
			break;
		}
		case DIR_PROJ: {
			path_calc_rel_s(build_dir, proj_dir, '/', &tmp);
			buf.len = 0;
			str_cat(&buf, STRV("${CMAKE_SOURCE_DIR}/"));
			str_cat(&buf, STRVS(tmp));
			val = STRVS(buf);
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

		var_convert(&buf, '{', '}', '{', '}');

		fs_writes(drv->fs, f, STRV("set("));
		fs_writes(drv->fs, f, vars.vars[i].name);
		fs_writes(drv->fs, f, STRV(" "));
		if (buf.len > 0) {
			fs_writes(drv->fs, f, STRVS(buf));
		}
		fs_writes(drv->fs, f, STRV(")\n"));
	}

	fs_writes(drv->fs,
		  f,
		  STRV("\n"
		       "enable_testing()\n"
		       "if(MSVC)\n"
		       "\tset(CMAKE_C_FLAGS_ASAN \"/Zi /fsanitize=address\")\n"
		       "\tset(CMAKE_EXE_LINKER_FLAGS_ASAN \"/DEBUG /INCREMENTAL:NO\")\n"
		       "\tset(extra_configs ASan)\n"
		       "elseif(CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		       "\tset(CMAKE_C_FLAGS_COVERAGE \"${CMAKE_C_FLAGS_DEBUG}\")\n"
		       "\tset(CMAKE_EXE_LINKER_FLAGS_COVERAGE \"--coverage\")\n"
		       "\tset(CMAKE_C_FLAGS_ASAN \"" ASAN_CFLAGS "\")\n"
		       "\tset(CMAKE_C_FLAGS_UBSAN \"" UBSAN_CFLAGS "\")\n"
		       "\tset(extra_configs Coverage ASan UBSan)\n"
		       "endif()\n"
		       "foreach(config IN ITEMS Coverage ASan UBSan)\n"
		       "\tif(config IN_LIST CONFIGS AND NOT config IN_LIST extra_configs)\n"
		       "\t\tmessage(FATAL_ERROR \"${config} is unsupported by ${CMAKE_C_COMPILER_ID}\")\n"
		       "\tendif()\n"
		       "endforeach()\n"
		       "if(is_multi_config)\n"
		       "\tlist(APPEND CMAKE_CONFIGURATION_TYPES ${extra_configs})\n"
		       "\tlist(REMOVE_DUPLICATES CMAKE_CONFIGURATION_TYPES)\n"
		       "endif()\n"
		       "\n"
		       "include(compile_commands.cmake)\n"
		       "if(_arch_count GREATER 0 AND _config_count GREATER 0)\n"
		       "\tinclude(ExternalProject)\n"
		       "\tforeach(arch IN LISTS ARCHS)\n"
		       "\t\tif (CMAKE_GENERATOR MATCHES \"^Visual Studio \")\n"
		       "\t\t\tif(arch STREQUAL \"x86\")\n"
		       "\t\t\t\tset(ARGS_ARCH -A Win32)\n"
		       "\t\t\telseif(arch STREQUAL \"host\")\n"
		       "\t\t\t\tset(ARGS_ARCH \"\")\n"
		       "\t\t\telse()\n"
		       "\t\t\t\tset(ARGS_ARCH -A ${arch})\n"
		       "\t\t\tendif()\n"
		       "\t\telse()\n"
		       "\t\t\tset(ARGS_ARCH \"-DARCH=${arch}\")\n"
		       "\t\tendif()\n"
		       "\n"
		       "\t\tif(is_multi_config)\n"
		       "\t\t\tlist(APPEND test_dependencies ${arch})\n"
		       "\t\t\tExternalProject_Add(${arch}\n"
		       "\t\t\t\tBUILD_ALWAYS TRUE\n"
		       "\t\t\t\tUSES_TERMINAL_BUILD TRUE\n"
		       "\t\t\t\tSOURCE_DIR ${CMAKE_SOURCE_DIR}\n"
		       "\t\t\t\tBINARY_DIR ${CMAKE_BINARY_DIR}/${arch}\n"
		       "\t\t\t\tINSTALL_COMMAND \"\"\n"
		       "\t\t\t\tCMAKE_ARGS -DARCHS= -DCONFIGS= ${ARGS_ARCH}\n"
		       "\t\t\t)\n"
		       "\t\t\tadd_test(\n"
		       "\t\t\t\tNAME ${arch}\n"
		       "\t\t\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --test-dir ${CMAKE_BINARY_DIR}/${arch} -C $<CONFIG>\n"
		       "\t\t\t)\n"
		       "\t\telse()\n"
		       "\t\t\tforeach(conf IN LISTS CONFIGS)\n"
		       "\t\t\t\tlist(APPEND test_dependencies ${arch}-${conf})\n"
		       "\t\t\t\tExternalProject_Add(${arch}-${conf}\n"
		       "\t\t\t\t\tBUILD_ALWAYS TRUE\n"
		       "\t\t\t\t\tUSES_TERMINAL_BUILD TRUE\n"
		       "\t\t\t\t\tSOURCE_DIR ${CMAKE_SOURCE_DIR}\n"
		       "\t\t\t\t\tBINARY_DIR ${CMAKE_BINARY_DIR}/${arch}-${conf}\n"
		       "\t\t\t\t\tINSTALL_COMMAND \"\"\n"
		       "\t\t\t\t\tCMAKE_ARGS -DARCHS= -DCONFIGS= ${ARGS_ARCH} -DCMAKE_BUILD_TYPE=${conf}\n"
		       "\t\t\t\t)\n"
		       "\t\t\t\tadd_test(\n"
		       "\t\t\t\t\tNAME ${arch}-${conf}\n"
		       "\t\t\t\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --test-dir ${CMAKE_BINARY_DIR}/${arch}-${conf}\n"
		       "\t\t\t\t)\n"
		       "\t\t\tendforeach()\n"
		       "\t\tendif()\n"
		       "\tendforeach()\n"
		       "\tif(CMAKE_EXPORT_COMPILE_COMMANDS)\n"
		       "\t\tadd_custom_target(cbuild-compile-commands ALL)\n"
		       "\t\tadd_dependencies(cbuild-compile-commands ${test_dependencies})\n"
		       "\t\tcbuild_compile_commands(cbuild-compile-commands ${test_dependencies})\n"
		       "\t\tset(test_dependencies cbuild-compile-commands)\n"
		       "\tendif()\n"
		       "else()\n"
		       "\tif (CMAKE_GENERATOR MATCHES \"^Visual Studio \")\n"
		       "\t\tif(CMAKE_GENERATOR_PLATFORM STREQUAL \"Win32\")\n"
		       "\t\t\tset(ARCH \"x86\")\n"
		       "\t\t\tset(ARGS_ARCH -A Win32)\n"
		       "\t\telseif(CMAKE_GENERATOR_PLATFORM STREQUAL \"\")\n"
		       "\t\t\tset(ARCH \"host\")\n"
		       "\t\telse()\n"
		       "\t\t\tset(ARCH \"${CMAKE_GENERATOR_PLATFORM}\")\n"
		       "\t\t\tset(ARGS_ARCH -A ${CMAKE_GENERATOR_PLATFORM})\n"
		       "\t\tendif()\n"
		       "\tendif()\n"
		       "\n"));

	for (int i = 0; i < __VARS_CNT; i++) {
		if (vars.vars[i].deps & ((1 << PN) | (1 << TN))) {
			continue;
		}

		if (!(vars.vars[i].deps & ((1 << ARCH) | (1 << CONFIG)))) {
			continue;
		}

		strv_t val = vars.vars[i].val;
		switch (i) {
		case DIR_OUT: {
			strv_t poutdir = proj_get_str(proj, proj->outdir);
			if (poutdir.len == 0) {
				break;
			}

			buf.len = 0;
			if (pathv_is_rel(STRVS(poutdir))) {
				str_cat(&buf, STRV("${DIR_PROJ}"));
			}
			str_cat(&buf, STRVS(poutdir));
			val = STRVS(buf);
			break;
		}
		case DIR_OUT_INT: {
			val = STRV("${CMAKE_BINARY_DIR}");
			break;
		}
		default:
			break;
		}

		if (val.data == NULL) {
			continue; // LCOV_EXCL_LINE
		}

		buf.len = 0;
		str_cat(&buf, val);

		var_convert(&buf, '{', '}', '{', '}');

		fs_writes(drv->fs, f, STRV("\tset("));
		fs_writes(drv->fs, f, vars.vars[i].name);
		fs_writes(drv->fs, f, STRV(" "));
		if (buf.len > 0) {
			fs_writes(drv->fs, f, STRVS(buf));
		}
		fs_writes(drv->fs, f, STRV(")\n"));
	}

	fs_writes(drv->fs,
		  f,
		  STRV("\n"
		       "\tif(CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		       "\t\tif(ARCH STREQUAL \"x64\")\n"
		       "\t\t\tset(CMAKE_C_FLAGS \"-m64\")\n"
		       "\t\telseif(ARCH STREQUAL \"x86\")\n"
		       "\t\t\tset(CMAKE_C_FLAGS \"-m32\")\n"
		       "\t\tendif()\n"
		       "\tendif()\n"));

	if (proj->pkgs.cnt > 0) {
		fs_writes(drv->fs,
			  f,
			  STRV("\tset(cbuild_progress_script \"${CMAKE_CURRENT_BINARY_DIR}/cbuild_progress.cmake\")\n"
			       "\tfile(WRITE \"${cbuild_progress_script}\" [=[\n"
			       "if(\"$ENV{CBUILD_PROGRESS}\" STREQUAL \"1\")\n"
			       "\tmessage(STATUS \"CBUILD_TARGET ${target}\")\n"
			       "endif()\n"
			       "]=])\n"));

		arr_t order = {0};
		ret |= arr_init(&order, proj->pkgs.cnt, sizeof(uint), alloc) == NULL || proj_graph_toposort_packages(proj, &order, alloc);

		uint i = 0;
		const uint *id;
		arr_foreach(&order, i, id)
		{
			const pkg_t *pkg = proj_get_pkg(proj, *id);

			path_t dir = {0};
			get_path(proj, pkg->strs + PKG_STR_PATH, &dir);
			path_push_s(&dir, STRV("pkg.cmake"), '/');
			const char *quote = strv_cspan(STRVS(dir), STRV(" \t")) < dir.len ? "\"" : "";
			dputf(DST_FS(drv->fs, f), "\n\tinclude(%s%s%s)\n", quote, dir.data, quote);

			ret |= gen_pkg(proj, &vars, drv->fs, i, build_dir, alloc);
		}

		arr_free(&order);
		fs_writes(drv->fs,
			  f,
			  STRV("\tif(cbuild_tests)\n"
			       "\t\tset(test_file \"${CMAKE_CURRENT_BINARY_DIR}/cbuild_tests.cmake\")\n"
			       "\t\tset_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES \"${test_file}\")\n"
			       "\t\tif(is_multi_config)\n"
			       "\t\t\tfile(WRITE \"${test_file}\" [=[\n"
			       "string(TOLOWER \"${CTEST_CONFIGURATION_TYPE}\" config)\n"
			       "set(config_file \"${CMAKE_CURRENT_LIST_DIR}/cbuild_tests-${config}.cmake\")\n"
			       "if(EXISTS \"${config_file}\")\n"
			       "\tinclude(\"${config_file}\")\n"
			       "else()\n"
			       "]=])\n"
			       "\t\t\tforeach(name IN LISTS test_dependencies)\n"
			       "\t\t\t\tfile(APPEND \"${test_file}\" \"  add_test([=[${name}]=] NOT_AVAILABLE)\\n\")\n"
			       "\t\t\tendforeach()\n"
			       "\t\t\tfile(APPEND \"${test_file}\" \"endif()\\n\")\n"
			       "\t\t\tset(test_file \"${CMAKE_CURRENT_BINARY_DIR}/cbuild_tests-$<LOWER_CASE:$<CONFIG>>.cmake\")\n"
			       "\t\tendif()\n"
			       "\t\tstring(CONCAT test_commands [=[\n"
			       "function(cbuild_add_test name program)\n"
			       "\tif(DEFINED ENV{CBUILD_LAUNCHER})\n"
			       "\t\tadd_test(\"${name}\" \"$ENV{CBUILD_LAUNCHER}\" --run \"${program}\")\n"
			       "\telse()\n"
			       "\t\tadd_test(\"${name}\" \"${program}\")\n"
			       "\tendif()\n"
			       "endfunction()\n"
			       "]=] \"${cbuild_tests}\")\n"
			       "\t\tfile(GENERATE OUTPUT \"${test_file}\" CONTENT \"${test_commands}\")\n"
			       "\tendif()\n"));
	}

	fs_writes(drv->fs,
		  f,
		  STRV("endif()\n"
		       "\n"
		       "if(is_multi_config)\n"
		       "\tset(ctest_config -C $<CONFIG>)\n"
		       "endif()\n"
		       "add_custom_target(cbuild-run-tests\n"
		       "\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure ${ctest_config}\n"
		       ")\n"
		       "if(test_dependencies)\n"
		       "\tadd_dependencies(cbuild-run-tests ${test_dependencies})\n"
		       "endif()\n"
		       "\n"));

	int has_tests = 0;
	uint i	      = 0;
	const target_t *target;
	list_foreach_all(&proj->targets, i, target)
	{
		if (target->type == TARGET_TYPE_TST) {
			has_tests = 1;
			break;
		}
	}

	if (has_tests) {
		ret |= gen_coverage(drv->fs, build_dir);
		fs_writes(drv->fs,
			  f,
			  STRV("if(NOT Coverage IN_LIST extra_configs)\n"
			       "\treturn()\n"
			       "endif()\n"
			       "if(_arch_count GREATER 0 AND _config_count GREATER 0)\n"
			       "\tset(coverage_builds)\n"
			       "\tset(coverage_lists)\n"
			       "\tforeach(arch IN LISTS ARCHS)\n"
			       "\t\tif(is_multi_config)\n"
			       "\t\t\tset(dir \"${CMAKE_BINARY_DIR}/${arch}\")\n"
			       "\t\telse()\n"
			       "\t\t\tset(dir \"${CMAKE_BINARY_DIR}/${arch}-Coverage\")\n"
			       "\t\t\tset(coverage_config -DCMAKE_BUILD_TYPE=Coverage)\n"
			       "\t\tendif()\n"
			       "\t\tlist(APPEND coverage_dirs \"${dir}\")\n"
			       "\t\tadd_custom_target(cbuild-coverage-${arch}\n"
			       "\t\t\tCOMMAND ${CMAKE_COMMAND} -S \"${CMAKE_SOURCE_DIR}\" -B \"${dir}\" -G \"${CMAKE_GENERATOR}\"\n"
			       "\t\t\t\t-DARCHS= -DCONFIGS= \"-DARCH=${arch}\" ${coverage_config}\n"
			       "\t\t\tCOMMAND ${CMAKE_COMMAND} --build \"${dir}\" --config Coverage --target cbuild-coverage-tests\n"
			       "\t\t\tUSES_TERMINAL VERBATIM\n"
			       "\t\t)\n"
			       "\t\tlist(APPEND coverage_builds cbuild-coverage-${arch})\n"
			       "\t\tlist(APPEND coverage_lists \"@${dir}/coverage-Coverage.txt\")\n"
			       "\tendforeach()\n"
			       "\tadd_custom_target(cbuild-coverage\n"
			       "\t\tCOMMAND sh \"${CMAKE_SOURCE_DIR}/coverage.sh\" \"${DIR_TMP_COV}\" \"$<BOOL:${OPEN}>\" "
			       "${coverage_lists}\n"
			       "\t\tUSES_TERMINAL VERBATIM\n"
			       "\t)\n"
			       "\tadd_dependencies(cbuild-coverage ${coverage_builds})\n"
			       "\tadd_custom_target(cov DEPENDS cbuild-coverage)\n"
			       "\tcbuild_compile_commands(cov ${coverage_dirs})\n"
			       "else()\n"
			       "\tadd_custom_target(cbuild-coverage-tests)\n"
			       "\tadd_dependencies(cbuild-coverage-tests ${test_dependencies})\n"
			       "\tfile(GENERATE OUTPUT \"${CMAKE_BINARY_DIR}/coverage-$<CONFIG>.txt\" CONTENT \"${coverage_tests}\")\n"
			       "endif()\n"));
	} else {
		fs_writes(drv->fs, f, STRV("add_custom_target(cbuild-coverage)\nadd_custom_target(cov DEPENDS cbuild-coverage)\n"));
	}

	fs_close(drv->fs, f);

	str_free(&buf);

	return ret || gen_file(drv->fs, build_dir, STRV("compile_commands.cmake"), compile_commands);
}

static gen_driver_t cmake = {
	.param = STRVT("C"),
	.desc  = "CMake",
	.gen   = gen_cmake,
};

GEN_DRIVER(cmake, &cmake);
