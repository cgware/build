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
		.arch    = STRV("host"),
		.config  = STRV("Debug"),
		.targets = STRV("all"),
		.open    = 1,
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
	return project.len + dir.len + 3 > sizeof(path->data) || !path_init(path, project) ||
	       !path_merge(path, dir) || !path_push(path, STRV(""));
}

int cbuild_generate(const cbuild_options_t *options, const gen_driver_t *driver, fs_t *fs, dst_t report, dst_t errors)
{
	if (!options || !driver || !driver->gen || !fs) {
		return 1;
	}

	gen_driver_t gen = *driver;
	gen.fs = fs;
	gen.alloc = fs->alloc;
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

static int run_targets(const runner_t *runner, const char *const options[], size_t count, strv_t targets, int visual_studio,
		       build_command_t command)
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
			ret = runner->run(runner->user, argv.data, command);
		}
	}

	arr_free(&argv);
	str_free(&names);

	return ret;
}

static int configure_cmake(const runner_t *runner, const char *build_path, const char *genbuild_path, const char *generator, str_t *arch,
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
	return runner->run(runner->user, argv, BUILD_CONFIGURE_CMAKE);
}

static int compile_cmake(const runner_t *runner, const char *build_path, strv_t targets, strv_t configurations, strv_t generator)
{
	int visual_studio = strv_starts_with(generator, STRV("Visual Studio "));
	int multi_config  = visual_studio || strv_eq(generator, STRV("Ninja Multi-Config")) || strv_eq(generator, STRV("Xcode"));
	str_t configs = strn(configurations.len ? configurations.data : "", configurations.len, configurations.len + 1);
	if (!configs.data) {
		return 1;
	}

	size_t off	   = 0;
	const char *config = next_word(&configs, &off);
	int ret;
	do {
		int use_config	      = multi_config && config;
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
		ret = run_targets(runner, options, sizeof(options) / sizeof(options[0]), targets, visual_studio, BUILD_COMPILE_CMAKE);
	} while (!ret && multi_config && (config = next_word(&configs, &off)));

	str_free(&configs);

	return ret;
}

int cbuild_compile(const cbuild_options_t *options, const gen_driver_t *driver, cbuild_run_fn run, void *user)
{
	if (!options || !driver || !run) {
		return 1;
	}

	path_t build, generator;
	if (build_path(&build, options->project, options->build_dir) ||
	    build_path(&generator, options->project, options->generator_dir)) {
		return 1;
	}

	runner_t runner = {.run = run, .user = user};
	strv_t arch = options->arch, conf = options->config;
	str_t arch_arg = arch.len ? strf("ARCHS=%.*s", (int)arch.len, arch.data) : STR_NULL;
	str_t conf_arg = conf.len ? strf("CONFIGS=%.*s", (int)conf.len, conf.data) : STR_NULL;
	int ret = 0;
	if ((arch.len && !arch_arg.data) || (conf.len && !conf_arg.data)) {
		ret = 1;
	} else if (strv_eq(driver->param, STRV("M"))) {
		const char *args[] = {
			"make", "CBUILD_PROGRESS=1", "-C", build.data, arch_arg.data, conf_arg.data, options->open ? "OPEN=1" : "OPEN=0"};
		ret = run_targets(&runner, args, sizeof(args) / sizeof(*args), options->targets, 0, BUILD_COMPILE_MAKE);
	} else if (strv_eq(driver->param, STRV("C"))) {
		strv_t name = options->cmake_generator;
		if (!options->compile_only) {
			str_t backend = strn(name.data, name.len, name.len + 1);
			ret = backend.data ? configure_cmake(&runner, build.data, generator.data, backend.data, &arch_arg, &conf_arg,
							     options->open)
					   : 1;
			str_free(&backend);
		}
		if (!ret) {
			ret = compile_cmake(&runner, generator.data, options->targets, conf, name);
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
