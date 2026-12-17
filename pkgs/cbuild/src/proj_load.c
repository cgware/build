#include "proj_load.h"

#include "mod.h"
#include "mod_base.h"
#include "proj_cfg.h"

int proj_load(proj_t *proj, fs_t *fs, strv_t dir, config_fs_mode_t mode, alloc_t alloc, dst_t report, dst_t errors)
{
	if (!proj) {
		return 1;
	}

	*proj = (proj_t){0};
	path_t proj_abs, path;
	if (!dir.len || fs_resolve(fs, STRV_NULL, dir, &proj_abs) || !fs_isdir(fs, dir) ||
	    dir.len + 2 > sizeof(path.data) || !path_init(&path, dir) || !path_push(&path, STRV(""))) {
		dputf(errors, "Cannot open project directory '%.*s'\n", (int)dir.len, dir.data ? dir.data : "");
		return 1;
	}

	config_t config = {0};
	strv_t l, name;
	pathv_rsplit(STRVS(proj_abs), &l, &name);
	if (name.len == 0) {
		pathv_rsplit(l, NULL, &name);
	}

	int ret		       = 1;
	registry_t registry    = {0};
	config_schema_t schema = {0};
	config_t tmp_config    = {0};
	driver_t *next	       = DRIVER_START;
	proc_t proc	       = {0};
	str_t buf	       = strz(1024);
	int offline	       = mode == CONFIG_FS_OFFLINE;

	if (!buf.data || (!offline && !proc_init(&proc, 0, 0, alloc)) || !registry_init(&registry, 16, alloc) ||
	    !config_schema_init(&schema, 16, alloc) || mod_base_init(0, &schema, alloc)) {
		goto cleanup;
	}

	for (; next < DRIVER_END; next++) {
		if (next->type != DRIVER_TYPE_MOD) {
			continue;
		}

		mod_t *mod = next->data;
		if (mod->init && mod->init(mod, 2, &schema, alloc)) {
			goto cleanup;
		}
	}

	if (!config_init(&config, 16, alloc) || !config_init(&tmp_config, 16, alloc)) {
		goto cleanup;
	}

	if (config_fs(&config,
		      &tmp_config,
		      &schema,
		      &registry,
		      fs,
		      offline ? NULL : &proc,
		      STRVS(path),
		      STRV_NULL,
		      name,
		      mode,
		      &buf,
		      alloc,
		      errors)) {
		goto cleanup;
	}

	if (report.puts || report.putv) {
		report.off += config_print(&config, &schema, &registry, report);
	}
	ret = !proj_init(proj, registry.pkgs.cnt, registry.tgts.cnt, alloc) ||
	      proj_set_str(proj, proj->name, name) || proj_cfg(proj, &config, &schema, &registry);

	if (!ret) {
		proj->missing  = config.missing;
		config.missing = (strbuf_t){0};
		if (report.puts || report.putv) {
			proj_print(proj, report);
		}
	}

cleanup:
	if (ret) {
		proj_free(proj);
	}
	config_free(&config);
	config_free(&tmp_config);

	for (driver_t *i = DRIVER_START; i < next; i++) {
		if (i->type != DRIVER_TYPE_MOD) {
			continue;
		}

		mod_t *mod = i->data;
		if (mod->free) {
			mod->free(mod);
		}
	}

	config_schema_free(&schema);
	registry_free(&registry);
	proc_free(&proc);
	str_free(&buf);

	return ret;
}
