#include "cbuild.h"

#include "cproc.h"
#include "proj_gen.h"

#include <stdlib.h>
#ifndef C_WIN
	#include <sys/stat.h>
	#include <unistd.h>
#endif

#define CMAKE_VISUAL_STUDIO "Visual Studio 18 2026"

cbuild_options_t cbuild_defaults(void)
{
	return (cbuild_options_t){
		.project       = STRV("."),
		.build_dir     = STRV("tmp/build"),
		.generator_dir = STRV("build"),
#ifdef C_WIN
		.cmake_generator = STRV(CMAKE_VISUAL_STUDIO),
#else
		.cmake_generator = STRV("Unix Makefiles"),
#endif
		.arch	 = STRV("host"),
		.config	 = STRV("Debug"),
		.targets = STRV("all"),
	};
}

strv_t cbuild_default_generator(void)
{
#ifdef C_WIN
	return STRV("C");
#else
	return STRV("M");
#endif
}

static int build_path(path_t *path, strv_t project, strv_t dir)
{
	return project.len + dir.len + 3 > sizeof(path->data) || !path_init(path, project) || !path_merge(path, dir) ||
	       !path_push(path, STRV(""));
}

int cbuild_generate(const cbuild_options_t *options, const gen_driver_t *driver, fs_t *fs, dst_t report, dst_t errors)
{
	if (!options || !driver || !driver->gen || !fs) {
		return 1;
	}

	gen_driver_t gen = *driver;
	gen.fs		 = fs;
	gen.alloc	 = fs->alloc;
	path_t dir, build;
	if (build_path(&dir, options->project, STRV_NULL) || build_path(&build, options->project, options->build_dir)) {
		return 1;
	}

	proj_t proj;
	config_fs_mode_t mode = options->develop ? CONFIG_FS_DEVELOP : CONFIG_FS_DEFAULT;
	if (proj_load(&proj, fs, options->project, mode, gen.alloc, report, errors)) {
		return 1;
	}

	int ret = proj_gen(&proj, &gen, STRVS(dir), STRVS(build));
	proj_free(&proj);
	return ret;
}

typedef struct runner_s {
	cbuild_run_fn run;
	void *user;
} runner_t;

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

static int run_command(const runner_t *runner, arr_t *argv, build_command_t command)
{
	const char *end = NULL;
	return arr_addv(argv, &end, NULL) ? 1 : runner->run(runner->user, argv->data, command);
}

static int run_targets(const runner_t *runner, const char *const options[], size_t count, strv_t targets, int visual_studio,
		       int last_config, build_command_t command)
{
	arr_t argv  = {0};
	str_t names = strn(targets.len ? targets.data : "", targets.len, targets.len + 1);
	int ret	    = 1;
	if (names.data && arr_init(&argv, (uint)count + 4, sizeof(const char *), ALLOC_STD)) {
		ret = 0;
		for (size_t i = 0; i < count; i++) {
			if (options[i]) {
				ret |= arr_addv(&argv, &options[i], NULL);
			}
		}

		uint first_target = argv.cnt;
		int coverage	  = 0;
		size_t off	  = 0;
		const char *word;
		while ((word = next_word(&names, &off))) {
			if (strv_eq(strv_cstr(word), STRV("cov"))) {
				coverage = 1;
				continue;
			}

			if (visual_studio && strv_eq(strv_cstr(word), STRV("all"))) {
				word = "all_build";
			} else if (command == BUILD_COMPILE_CMAKE && strv_eq(strv_cstr(word), STRV("test"))) {
				word = "cbuild-run-tests";
			}

			ret |= arr_addv(&argv, &word, NULL);
		}

		if (!ret && (!coverage || argv.cnt > first_target)) {
			ret = run_command(runner, &argv, command);
		}

		if (!ret && coverage && last_config) {
			word = argv.cnt > first_target ? "cbuild-coverage" : "cov";
			arr_reset(&argv, first_target);
			ret = arr_addv(&argv, &word, NULL) ? 1 : run_command(runner, &argv, command);
		}
	}

	arr_free(&argv);
	str_free(&names);

	return ret;
}

static int configure_cmake(const runner_t *runner, const char *build_path, const char *genbuild_path, const char *generator, str_t *arch,
			   str_t *conf)
{
	const char *argv[12] = {"cmake", "-S", build_path, "-B", genbuild_path, "-G", generator};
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
	argv[count] = NULL;
	return runner->run(runner->user, argv, BUILD_CONFIGURE_CMAKE);
}

static int compile_cmake(const runner_t *runner, const char *build_path, const cbuild_options_t *opts)
{
	strv_t generator      = opts->cmake_generator;
	strv_t configurations = opts->config;
	int visual_studio     = strv_starts_with(generator, STRV("Visual Studio "));
	int ninja_multi	      = strv_eq(generator, STRV("Ninja Multi-Config"));
	int multi_config      = visual_studio || ninja_multi || strv_eq(generator, STRV("Xcode"));
	str_t configs	      = strn(configurations.len ? configurations.data : "", configurations.len, configurations.len + 1);
	str_t selected	      = STR_NULL;
	if (ninja_multi && configurations.len) {
		selected = strf("CBUILD_CONFIGS=%.*s", (int)configurations.len, configurations.data);
	}
	if (!configs.data || (ninja_multi && configurations.len && !selected.data)) {
		str_free(&configs);
		str_free(&selected);
		return 1;
	}

	size_t off	   = 0;
	const char *config = next_word(&configs, &off);
	int ret;
	do {
		const char *next      = multi_config ? next_word(&configs, &off) : NULL;
		int use_config	      = multi_config && config;
		const char *options[] = {"cmake",
					 "-E",
					 "env",
					 "CBUILD_PROGRESS=1",
					 selected.data,
					 opts->open ? "CBUILD_OPEN=1" : "CBUILD_OPEN=0",
					 "cmake",
					 "--build",
					 build_path,
					 use_config ? "--config" : NULL,
					 use_config ? config : NULL,
					 opts->targets.len ? "--target" : NULL};
		ret		      = run_targets(
			runner, options, sizeof(options) / sizeof(*options), opts->targets, visual_studio, !next, BUILD_COMPILE_CMAKE);
		config = next;
	} while (!ret && config);

	str_free(&selected);
	str_free(&configs);

	return ret;
}

int cbuild_compile(const cbuild_options_t *options, const gen_driver_t *driver, cbuild_run_fn run, void *user)
{
	if (!options || !driver || !run) {
		return 1;
	}

	path_t build, generator;
	if (build_path(&build, options->project, options->build_dir) || build_path(&generator, options->project, options->generator_dir)) {
		return 1;
	}

	runner_t runner = {.run = run, .user = user};
	strv_t arch = options->arch, conf = options->config;
	str_t arch_arg = arch.len ? strf("ARCHS=%.*s", (int)arch.len, arch.data) : STR_NULL;
	str_t conf_arg = conf.len ? strf("CONFIGS=%.*s", (int)conf.len, conf.data) : STR_NULL;
	int ret	       = 0;
	if ((arch.len && !arch_arg.data) || (conf.len && !conf_arg.data)) {
		ret = 1;
	} else if (strv_eq(driver->param, STRV("M"))) {
		const char *args[] = {
			"make", "CBUILD_PROGRESS=1", "-C", build.data, arch_arg.data, conf_arg.data, options->open ? "OPEN=1" : "OPEN=0"};
		ret = run_targets(&runner, args, sizeof(args) / sizeof(*args), options->targets, 0, 1, BUILD_COMPILE_MAKE);
	} else if (strv_eq(driver->param, STRV("C"))) {
		strv_t name = options->cmake_generator;
		if (!options->compile_only) {
			str_t backend = strn(name.data, name.len, name.len + 1);
			ret = backend.data ? configure_cmake(&runner, build.data, generator.data, backend.data, &arch_arg, &conf_arg) : 1;
			str_free(&backend);
		}
		if (!ret) {
			ret = compile_cmake(&runner, generator.data, options);
		}
	}
	str_free(&arch_arg);
	str_free(&conf_arg);
	return ret;
}

static int tool_available(const char *tool)
{
#ifdef C_WIN
	char path[_MAX_PATH];
	return _searchenv_s(tool, "PATH", path, sizeof(path)) == 0 && path[0];
#else
	strv_t paths = strv_cstr(cproc_getenv("PATH"));
	while (paths.data) {
		strv_t dir;
		strv_lsplit(paths, ':', &dir, &paths);
		str_t file = strf("%.*s/%s", (int)(dir.len ? dir.len : 1), dir.len ? dir.data : ".", tool);
		struct stat st;
		int found = file.data && !stat(file.data, &st) && S_ISREG(st.st_mode) && !access(file.data, X_OK);
		str_free(&file);
		if (found) {
			return 1;
		}
	}
	return 0;
#endif
}

int cbuild_check_tools(cbuild_tool_fn report, void *user)
{
#ifdef C_WIN
	const char *tools[] = {"cmake.exe", "git.exe", "cl.exe"};
#else
	const char *tools[] = {"make", "cmake", "git", "cc"};
#endif
	int failed = 0;
	for (size_t i = 0; i < sizeof(tools) / sizeof(*tools); i++) {
		int found = tool_available(tools[i]);
		if (report) {
			report(user, tools[i], found);
		}
		failed |= !found;
	}
	return failed;
}
