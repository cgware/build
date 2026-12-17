#include "args.h"
#include "build_log.h"
#include "cbuild.h"
#include "cproc.h"
#include "inspect.h"
#include "log.h"
#include "mem.h"

typedef struct cli_runner_s {
	const char *prefix;
	build_log_t log;
} cli_runner_t;

static int run_command(void *user, const char *const argv[], build_command_t command)
{
	cli_runner_t *runner = user;
	if (!runner->log.file && build_log_open(&runner->log, runner->prefix, argv[0])) {
		return 1;
	}
	return build_log_command(&runner->log, argv, command);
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

	if (argc > 1 && argv[1][0] != '-') {
		inspection_t inspection;
		if (inspect_parse(&inspection, argc - 1, argv + 1)) {
			return 1;
		}

		fs_t fs;
		if (!fs_init(&fs, 0, 0, ALLOC_STD)) {
			return 1;
		}
		int sink = log_add_file(stderr, LOG_ERROR);
		proj_t proj;
		int ret = proj_load(&proj, &fs, inspection.project, CONFIG_FS_OFFLINE, ALLOC_STD, DST_NONE(), DST_FILE(stderr));
		if (!ret) {
			ret = inspect_project(&inspection, &proj);
			proj_free(&proj);
		}
		fs_free(&fs);
		if (sink >= 0) {
			log_remove_callback(sink);
		}
		return ret;
	}

	if (argc > 1 && (strv_eq(strv_cstr(argv[1]), STRV("--help")) || strv_eq(strv_cstr(argv[1]), STRV("-h")))) {
		inspect_usage();
	}

	cbuild_options_t options = cbuild_defaults();
	int generate = 0;
	int gen = 0;

	size_t cursor = 0, count = 0;
	while (gen_next(&cursor)) {
		count++;
	}
	opt_enum_val_t *gens = mem_alloc(count * sizeof(*gens));
	if (!gens || !count) {
		mem_free(gens, count * sizeof(*gens));
		return 1;
	}

	cursor = 0;
	for (size_t i = 0; i < count; i++) {
		gen_driver_t *drv = gen_next(&cursor);
		gens[i] = (opt_enum_val_t){.param = drv->param, .desc = drv->desc, .priv = drv};
		if (strv_eq(drv->param, cbuild_default_generator())) {
			gen = (int)i;
		}
	}

	const opt_enum_t gens_desc = {
		.name	   = "Generators",
		.vals	   = gens,
		.vals_size = count * sizeof(*gens),
	};

	opt_t opts[] = {
		OPT('p', "project", OPT_STR, "<path>", "Specify project directory", &options.project, {0}, OPT_OPT),
		OPT('b', "build", OPT_STR, "<path>", "Specify build directory", &options.build_dir, {0}, OPT_OPT),
		OPT('g', "generator", OPT_ENUM, "<generator>", "Specify build system generator", &gen, gens_desc, OPT_OPT),
		OPT('t', "target", OPT_STR, "<target>", "Specify targets to build", &options.targets, {0}, OPT_OPT),
		OPT('a', "arch", OPT_STR, "<arch>", "Specify architectures to build", &options.arch, {0}, OPT_OPT),
		OPT('c', "config", OPT_STR, "<config>", "Specify configurations to build", &options.config, {0}, OPT_OPT),
		OPT('B', "gen-build", OPT_STR, "<path>", "Specify generator build directory", &options.generator_dir, {0}, OPT_OPT),
		OPT('G', "gen-gen", OPT_STR, "<generator-generator>", "Specify generator generator", &options.cmake_generator, {0}, OPT_OPT),
		OPT('O', "open", OPT_BOOL, "<0/1>", "Open the HTML coverage report", &options.open, {0}, OPT_OPT),
		OPT('S', "generate", OPT_NONE, NULL, "Only generate", &generate, {0}, OPT_OPT),
		OPT('C', "compile", OPT_NONE, NULL, "Only compile", &options.compile_only, {0}, OPT_OPT),
		OPT('d', "develop", OPT_NONE, NULL, "Use development dependency URLs", &options.develop, {0}, OPT_OPT),
	};

	if (args_parse(argc, argv, opts, sizeof(opts), DST_STD())) {
		mem_free(gens, count * sizeof(*gens));
		return 1;
	}

	const gen_driver_t *driver = gens[gen].priv;
	mem_free(gens, count * sizeof(*gens));

	int sink = log_add_file(stderr, LOG_ERROR);
	build_log_t report = {0};
	char prefix[sizeof(report.path)];
	int report_status = build_log_prefix(prefix, sizeof(prefix), options.project) || build_log_open(&report, prefix, "build");
	if (!report_status && !options.compile_only) {
		fs_t fs;
		if (fs_init(&fs, 0, 0, ALLOC_STD)) {
			report_status = cbuild_generate(&options, driver, &fs, build_log_dst(&report), DST_STD());
			fs_free(&fs);
		} else {
			report_status = 1;
		}
	}

	int ret = 0;
	if (!report_status && !generate) {
		cproc_output_share_t *share = NULL;
		if (options.targets.len && !strv_eq(options.targets, STRV("all"))) {
			ret = share_output(&share);
		}
		cli_runner_t runner = {.prefix = prefix};
		if (!ret) {
			ret = cbuild_compile(&options, driver, run_command, &runner);
		}
		if (runner.log.file) {
			ret = build_log_close(&runner.log, ret);
		}
		cproc_output_unshare(share);
	}

	if (sink >= 0) {
		log_remove_callback(sink);
	}
	if (report.file) {
		mem_print(build_log_dst(&report));
		report_status = build_log_close(&report, report_status);
	}
	return report_status || ret;
}
