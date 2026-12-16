#include "args.h"
#include "build_log.h"
#include "config_fs.h"
#include "cproc.h"
#include "log.h"
#include "mem.h"
#include "mod.h"
#include "mod_base.h"
#include "path.h"
#include "platform.h"
#include "proj_cfg.h"
#include "proj_gen.h"

static int build(proc_t *proc, strv_t proj_dir, gen_driver_t *gen_driver, strv_t build_rel, int develop, str_t *buf, dst_t report)
{
	fs_t fs = {0};
	fs_init(&fs, 0, 0, ALLOC_STD);

	if (fs_getcwd(&fs, buf)) {
		return 1;
	}

	if (buf->data[buf->len] != '/' && buf->data[buf->len] != '\\') {
		str_cat(buf, STRV(SEP));
	}

	path_t proj_abs = {0};
	path_init(&proj_abs, STRVS(*buf));
	path_merge(&proj_abs, proj_dir);

	path_t proj_rel = {0};
	path_init(&proj_rel, proj_dir);
	path_push(&proj_rel, STRV(""));

	strv_t l, name;
	pathv_rsplit(STRVS(proj_abs), &l, &name);
	if (name.len == 0) {
		pathv_rsplit(l, NULL, &name);
	}

	log_info("cbuild", "config", NULL, "loading project: '%.*s'", proj_abs.len, proj_abs.data);

	int ret		       = 1;
	registry_t registry    = {0};
	config_schema_t schema = {0};
	config_t config	       = {0};
	config_t tmp_config    = {0};
	proj_t proj	       = {0};
	driver_t *next	       = DRIVER_START;

	if (registry_init(&registry, 16, ALLOC_STD) == NULL || config_schema_init(&schema, 16, ALLOC_STD) == NULL ||
	    mod_base_init(0, &schema, ALLOC_STD)) {
		goto cleanup;
	}

	for (; next < DRIVER_END; next++) {
		if (next->type != DRIVER_TYPE_MOD) {
			continue;
		}

		mod_t *mod = next->data;
		if (mod->init && mod->init(mod, 2, &schema, ALLOC_STD)) {
			goto cleanup;
		}
	}

	if (config_init(&config, 16, ALLOC_STD) == NULL || config_init(&tmp_config, 16, ALLOC_STD) == NULL) {
		goto cleanup;
	}

	if (config_fs(&config,
		      &tmp_config,
		      &schema,
		      &registry,
		      &fs,
		      proc,
		      STRVS(proj_rel),
		      STRV_NULL,
		      name,
		      develop,
		      buf,
		      ALLOC_STD,
		      DST_STD())) {
		goto cleanup;
	}

	log_info("cbuild", "main", NULL, "config:");
	config_print(&config, &schema, &registry, report);

	if (proj_init(&proj, registry.pkgs.cnt, registry.tgts.cnt, ALLOC_STD) == NULL || proj_set_str(&proj, proj.name, name) ||
	    proj_cfg(&proj, &config, &schema, &registry)) {
		goto cleanup;
	}

	log_info("cbuild", "main", NULL, "project:");
	proj_print(&proj, report);

	gen_driver->fs = &fs;
	ret	       = proj_gen(&proj, gen_driver, STRVS(proj_rel), build_rel);

cleanup:
	proj_free(&proj);
	config_free(&tmp_config);
	config_free(&config);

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
	fs_free(&fs);

	return ret;
}

static char *next_word(str_t *str, size_t *off)
{
	strv_t spaces = STRV(" \t");
	*off += strv_span(strv_skip(STRVS(*str), *off), spaces);
	if (*off == str->len) {
		return NULL;
	}

	char *word = str->data + *off;
	*off += strv_cspan(strv_skip(STRVS(*str), *off), spaces);
	if (*off < str->len) {
		str->data[(*off)++] = '\0';
	}
	return word;
}

static int run_targets(build_log_t *log, const char *const options[], size_t count, strv_t targets, int visual_studio,
		       build_command_t command)
{
	arr_t argv  = {0};
	str_t names = strn(targets.data, targets.len, targets.len + 1);
	int ret	    = 1;
	if (names.data && arr_init(&argv, (uint)count + 4, sizeof(const char *), ALLOC_STD)) {
		ret = 0;
		for (size_t i = 0; i < count; i++) {
			if (options[i]) {
				ret |= arr_addv(&argv, &options[i], NULL);
			}
		}

		size_t off = 0;
		const char *word;
		while ((word = next_word(&names, &off))) {
			if (visual_studio && strv_eq(strv_cstr(word), STRV("all"))) {
				word = "all_build";
			} else if (command == BUILD_COMPILE_CMAKE && strv_eq(strv_cstr(word), STRV("test"))) {
				word = "cbuild-run-tests";
			}
			ret |= arr_addv(&argv, &word, NULL);
		}

		const char *end = NULL;
		ret |= arr_addv(&argv, &end, NULL);
		if (!ret) {
			ret = build_log_command(log, argv.data, command);
		}
	}

	arr_free(&argv);
	str_free(&names);

	return ret;
}

static int configure_cmake(build_log_t *log, const char *build_path, const char *genbuild_path, const char *generator, str_t *arch,
			   str_t *conf, int open)
{
	const char *argv[13] = {"cmake", "-S", build_path, "-B", genbuild_path, "-G", generator};
	size_t count	     = 7;
	str_t *settings[]    = {arch, conf};
	for (size_t i = 0; i < sizeof(settings) / sizeof(settings[0]); i++) {
		if (settings[i]->data) {
			for (char *p = settings[i]->data; *p; p++) {
				if (*p == ' ' || *p == '\t') {
					*p = ';';
				}
			}
			argv[count++] = "-D";
			argv[count++] = settings[i]->data;
		}
	}
	argv[count++] = open ? "-DOPEN=1" : "-DOPEN=0";
	argv[count]   = NULL;
	return build_log_command(log, argv, BUILD_CONFIGURE_CMAKE);
}

static int compile_cmake(build_log_t *log, const char *build_path, strv_t targets, strv_t configurations, int visual_studio)
{
	str_t configs = strn(configurations.data, configurations.len, configurations.len + 1);
	if (!configs.data) {
		return 1;
	}

	size_t off	   = 0;
	const char *config = next_word(&configs, &off);
	int ret;
	do {
		int use_config	      = visual_studio && config;
		const char *options[] = {"cmake",
					 "-E",
					 "env",
					 "CBUILD_PROGRESS=1",
					 "cmake",
					 "--build",
					 build_path,
					 use_config ? "--config" : NULL,
					 use_config ? config : NULL,
					 targets.len ? "--target" : NULL};
		ret = run_targets(log, options, sizeof(options) / sizeof(options[0]), targets, visual_studio, BUILD_COMPILE_CMAKE);
	} while (!ret && visual_studio && (config = next_word(&configs, &off)));

	str_free(&configs);

	return ret;
}

static int compile(const char *log_prefix, const gen_driver_t *gen_driver, const char *build_path, const char *genbuild_path,
		   strv_t gen_gen, strv_t arch, strv_t conf, strv_t target, int open, int compile_only)
{
	str_t arch_arg	= arch.len ? strf("ARCHS=%.*s", (int)arch.len, arch.data) : STR_NULL;
	str_t conf_arg	= conf.len ? strf("CONFIGS=%.*s", (int)conf.len, conf.data) : STR_NULL;
	build_log_t log = {0};
	int ret		= 0;
	if ((arch.len && !arch_arg.data) || (conf.len && !conf_arg.data)) {
		ret = 1;
	} else if (strv_eq(gen_driver->param, STRV("M"))) {
		ret = build_log_open(&log, log_prefix, "make");
		if (!ret) {
			const char *options[] = {
				"make", "CBUILD_PROGRESS=1", "-C", build_path, arch_arg.data, conf_arg.data, open ? "OPEN=1" : "OPEN=0"};
			ret = run_targets(&log, options, sizeof(options) / sizeof(options[0]), target, 0, BUILD_COMPILE_MAKE);
		}
	} else if (strv_eq(gen_driver->param, STRV("C"))) {
		ret = build_log_open(&log, log_prefix, "cmake");
		if (!ret && !compile_only) {
			ret = configure_cmake(&log, build_path, genbuild_path, gen_gen.data, &arch_arg, &conf_arg, open);
		}

		if (!ret) {
			ret = compile_cmake(&log, genbuild_path, target, conf, strv_eq(gen_gen, STRV("Visual Studio 18 2026")));
		}
	}
	str_free(&arch_arg);
	str_free(&conf_arg);
	return log.file ? build_log_close(&log, ret) : ret;
}

static int run_executable(const char *const argv[])
{
	strv_t shared = strv_cstr(cproc_getenv("CBUILD_OUTPUT"));
	char token[CPROC_OUTPUT_TOKEN_SIZE];
	if (!argv[0] || !shared.len || shared.len >= sizeof(token)) {
		dputf(DST_FILE(stderr), "Missing executable or build output session\n");
		return 1;
	}

	mem_copy(token, sizeof(token), shared.data, shared.len + 1);
	// The application owns its streams and may redirect its own children.
	if (cproc_unsetenv("CBUILD_LAUNCHER") || cproc_unsetenv("CBUILD_OUTPUT")) {
		dputf(DST_FILE(stderr), "Cannot clear the executable launcher environment\n");
		return 1;
	}

	int code;
	cerr_t err = cproc_exec_shared(token, argv, &code);
	if (err) {
		dputf(DST_FILE(stderr), "Cannot launch %s with build output streams: %s\n", argv[0], cerr_str(err));
		return 1;
	}

	return code;
}

static int share_output(cproc_output_share_t **share)
{
	char token[CPROC_OUTPUT_TOKEN_SIZE], executable[32768];
	cerr_t err = cproc_executable_path(executable, sizeof(executable));
	if (!err) {
		err = cproc_output_share(share, token, sizeof(token), ALLOC_STD);
	}

	if (err) {
		dputf(DST_FILE(stderr), "Cannot share executable output: %s\n", cerr_str(err));
		return 1;
	}

	if (cproc_setenv("CBUILD_OUTPUT", token, 1) || cproc_setenv("CBUILD_LAUNCHER", executable, 1)) {
		dputf(DST_FILE(stderr), "Cannot set the executable launcher environment\n");
		return 1;
	}

	return 0;
}

int main(int argc, const char **argv)
{
	if (argc >= 2 && strv_eq(strv_cstr(argv[1]), STRV("--run"))) {
		return run_executable(argv + 2);
	}

	mem_stats_t mem_stats = {0};
	mem_stats_set(&mem_stats);

	c_print_init();

	strv_t proj_dir	 = STRV(".");
	strv_t build_dir = STRV("tmp/build");
	strv_t target	 = STRV("all");
	strv_t arch	 = STRV("host");
	strv_t conf	 = STRV("Debug");
	strv_t gen_build = STRV("build");
#ifdef C_WIN
	strv_t gen_gen = STRV("Visual Studio 18 2026");
#else
	strv_t gen_gen = STRV("Unix Makefiles");
#endif
	int open     = 1;
	int comp     = 0;
	int generate = 0;
	int develop  = 0;

	int gen = 0;

	int gen_drivers_cnt = 0;

	for (driver_t *i = DRIVER_START; i < DRIVER_END; i++) {
		if (i->type == GEN_DRIVER_TYPE) {
			gen_drivers_cnt++;
		}
	}

	opt_enum_val_t *gens = mem_alloc(gen_drivers_cnt * sizeof(opt_enum_val_t));
	if (gens == NULL) {
		return 1;
	}

	gen_drivers_cnt = 0;

	for (driver_t *i = DRIVER_START; i < DRIVER_END; i++) {
		if (i->type == GEN_DRIVER_TYPE) {
			gen_driver_t *drv     = i->data;
			gens[gen_drivers_cnt] = (opt_enum_val_t){
				.param = drv->param,
				.desc  = drv->desc,
				.priv  = drv,
			};
#ifdef C_WIN
			strv_t param = STRV("C");
#else
			strv_t param = STRV("M");
#endif
			if (strv_eq(drv->param, param)) {
				gen = gen_drivers_cnt;
			}
			gen_drivers_cnt++;
		}
	}

	const opt_enum_t gens_desc = {
		.name	   = "Generators",
		.vals	   = gens,
		.vals_size = gen_drivers_cnt * sizeof(opt_enum_val_t),
	};

	opt_t opts[] = {
		OPT('p', "project", OPT_STR, "<path>", "Specify project directory", &proj_dir, {0}, OPT_OPT),
		OPT('b', "build", OPT_STR, "<path>", "Specify build directory", &build_dir, {0}, OPT_OPT),
		OPT('g', "generator", OPT_ENUM, "<generator>", "Specify build system generator", &gen, gens_desc, OPT_OPT),
		OPT('t', "target", OPT_STR, "<target>", "Specify targets to build", &target, {0}, OPT_OPT),
		OPT('a', "arch", OPT_STR, "<arch>", "Specify architectures to build", &arch, {0}, OPT_OPT),
		OPT('c', "config", OPT_STR, "<config>", "Specify configurations to build", &conf, {0}, OPT_OPT),
		OPT('B', "gen-build", OPT_STR, "<path>", "Specify generator build directory", &gen_build, {0}, OPT_OPT),
		OPT('G', "gen-gen", OPT_STR, "<generator-generator>", "Specify generator generator", &gen_gen, {0}, OPT_OPT),
		OPT('O', "open", OPT_BOOL, "<0/1>", "Open", &open, {0}, OPT_OPT),
		OPT('S', "generate", OPT_NONE, NULL, "Only generate", &generate, {0}, OPT_OPT),
		OPT('C', "compile", OPT_NONE, NULL, "Only compile", &comp, {0}, OPT_OPT),
		OPT('d', "develop", OPT_NONE, NULL, "Use development dependency URLs", &develop, {0}, OPT_OPT),
	};

	if (args_parse(argc, argv, opts, sizeof(opts), DST_STD())) {
		mem_free(gens, gen_drivers_cnt * sizeof(opt_enum_val_t));
		return 1;
	}

	path_t build_rel = {0};
	path_init(&build_rel, STRVS(proj_dir));
	path_merge(&build_rel, build_dir);
	path_push(&build_rel, STRV(""));

	path_t genbuild_rel = {0};
	path_init(&genbuild_rel, STRVS(proj_dir));
	path_merge(&genbuild_rel, gen_build);
	path_push(&genbuild_rel, STRV(""));

	gen_driver_t *gen_driver = (gen_driver_t *)gens[gen].priv;
	gen_driver->alloc	 = ALLOC_STD;
	mem_free(gens, gen_drivers_cnt * sizeof(opt_enum_val_t));

	str_t buf = strz(1024);
	if (buf.data == NULL) {
		return 1;
	}

	proc_t proc = {0};
	proc_init(&proc, 0, 0, ALLOC_STD);

	int sink	   = log_add_file(stderr, LOG_ERROR);
	build_log_t report = {0};
	char log_prefix[sizeof(report.path)];
	int report_status = build_log_prefix(log_prefix, sizeof(log_prefix), proj_dir) || build_log_open(&report, log_prefix, "build");
	if (!report_status && !comp) {
		report_status = build(&proc, proj_dir, gen_driver, STRVS(build_rel), develop, &buf, build_log_dst(&report));
	}

	int ret = 0;
	if (!report_status && !generate) {
		cproc_output_share_t *share = NULL;
		if (target.len && !strv_eq(target, STRV("all"))) {
			ret = share_output(&share);
		}
		if (!ret) {
			ret = compile(log_prefix, gen_driver, build_rel.data, genbuild_rel.data, gen_gen, arch, conf, target, open, comp);
		}
		cproc_output_unshare(share);
	}

	str_free(&buf);
	proc_free(&proc);

	if (sink >= 0) {
		log_remove_callback(sink);
	}
	if (report.file) {
		mem_print(build_log_dst(&report));
		report_status = build_log_close(&report, report_status);
	}
	return report_status || ret;
}
