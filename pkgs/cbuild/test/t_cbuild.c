#include "cbuild.h"
#include "cbuild_output.h"

#include "mem.h"
#include "test.h"

typedef struct commands_s {
	char lines[3][512];
	build_command_t commands[3];
	uint count;
	uint fail_at;
} commands_t;

static int record(void *user, const char *const argv[], build_command_t command)
{
	commands_t *calls = user;
	if (calls->count >= 3) {
		return 1;
	}

	calls->commands[calls->count] = command;
	dst_t dst = DST_BUF(calls->lines[calls->count]);
	for (uint i = 0; argv[i]; i++) {
		dst.off += dputf(dst, "%s%s", i ? "|" : "", argv[i]);
	}
	return ++calls->count == calls->fail_at ? 7 : 0;
}

TEST(generate_project)
{
	START;

	fs_t fs;
	fs_init(&fs, 8, 1, ALLOC_STD);
	cbuild_options_t opts = cbuild_defaults();
	opts.project = STRV("app");
	EXPECT_NOT_NULL(gen_find_param(cbuild_default_generator()));
	const gen_driver_t *driver = gen_find_param(STRV("N"));
	fs_t *original = driver->fs;
	EXPECT_EQ(cbuild_generate(NULL, driver, &fs, DST_NONE(), DST_NONE()), 1);
	EXPECT_EQ(cbuild_generate(&opts, driver, &fs, DST_NONE(), DST_NONE()), 1);
	fs_mkpath(&fs, STRV_NULL, STRV("app/src"));
	EXPECT_EQ(cbuild_generate(&opts, driver, &fs, DST_NONE(), DST_NONE()), 0);
	EXPECT_PTR(driver->fs, original);
	EXPECT_EQ(fs_isdir(&fs, STRV("app/tmp/build")), 1);
	fs_free(&fs);

	END;
}

TEST(make_commands)
{
	START;

	const gen_driver_t *make = gen_find_param(STRV("M"));
	cbuild_options_t opts = cbuild_defaults();
	opts.targets = STRV("  all\ttest  ");
	opts.open = 0;
	commands_t calls = {0};
	EXPECT_EQ(cbuild_compile(&opts, make, record, &calls), 0);
	EXPECT_EQ(calls.count, 1);
	EXPECT_EQ(calls.commands[0], BUILD_COMPILE_MAKE);
	EXPECT_NOT_NULL(strv_find(strv_cstr(calls.lines[0]), STRV("|ARCHS=host|CONFIGS=Debug|OPEN=0|all|test")));

	opts.targets = STRV("all test cov");
	commands_t mixed = {.fail_at = 1};
	EXPECT_EQ(cbuild_compile(&opts, make, record, &mixed), 7);
	EXPECT_EQ(mixed.count, 1);
	EXPECT_NULL(strv_find(strv_cstr(mixed.lines[0]), STRV("|cov")));

	opts.targets = opts.config = opts.arch = STRV_NULL;
	calls.fail_at = 2;
	EXPECT_EQ(cbuild_compile(&opts, make, record, &calls), 7);
	EXPECT_NOT_NULL(strv_find(strv_cstr(calls.lines[1]), STRV("|OPEN=0")));
	EXPECT_NULL(strv_find(strv_cstr(calls.lines[1]), STRV("ARCHS=")));
	EXPECT_EQ(cbuild_compile(&opts, make, NULL, NULL), 1);
	mem_oom(1);
	EXPECT_EQ(cbuild_compile(&opts, make, record, &calls), 1);
	mem_oom(0);
	EXPECT_EQ(calls.count, 2);

	END;
}

TEST(cmake_commands)
{
	START;

	const gen_driver_t *cmake = gen_find_param(STRV("C"));
	cbuild_options_t opts = cbuild_defaults();
	opts.cmake_generator = STRV("Visual Studio 18 2026");
	opts.config = STRV("Debug Release");
	opts.arch = STRV("x64\tx86");
	opts.targets = STRV("all test");
	commands_t calls = {0};
	EXPECT_EQ(cbuild_compile(&opts, cmake, record, &calls), 0);
	EXPECT_EQ(calls.count, 3);
	EXPECT_EQ(calls.commands[0], BUILD_CONFIGURE_CMAKE);
	EXPECT_EQ(calls.commands[1], BUILD_COMPILE_CMAKE);
	strv_t settings = STRV("|-G|Visual Studio 18 2026|-D|ARCHS=x64;x86|-D|CONFIGS=Debug;Release");
	EXPECT_NOT_NULL(strv_find(strv_cstr(calls.lines[0]), settings));
	EXPECT_NOT_NULL(strv_find(strv_cstr(calls.lines[1]), STRV("|CBUILD_OPEN=0|")));
	EXPECT_NOT_NULL(strv_find(strv_cstr(calls.lines[1]), STRV("|--config|Debug|--target|all_build|cbuild-run-tests")));
	EXPECT_NOT_NULL(strv_find(strv_cstr(calls.lines[2]), STRV("|--config|Release|--target|all_build|cbuild-run-tests")));

	calls = (commands_t){.fail_at = 1};
	EXPECT_EQ(cbuild_compile(&opts, cmake, record, &calls), 7);
	EXPECT_EQ(calls.count, 1);
	opts.compile_only = 1;
	opts.cmake_generator = STRV("Ninja");
	opts.targets = STRV_NULL;
	EXPECT_EQ(cbuild_compile(&opts, cmake, record, &calls), 0);
	EXPECT_EQ(calls.count, 2);
	EXPECT_EQ(calls.commands[1], BUILD_COMPILE_CMAKE);
	EXPECT_NULL(strv_find(strv_cstr(calls.lines[1]), STRV("--config")));
	EXPECT_NULL(strv_find(strv_cstr(calls.lines[1]), STRV("--target")));

	calls = (commands_t){0};
	opts.cmake_generator = STRV("Ninja Multi-Config");
	opts.targets = STRV("cov test");
	opts.open = 1;
	EXPECT_EQ(cbuild_compile(&opts, cmake, record, &calls), 0);
	EXPECT_EQ(calls.count, 3);
	EXPECT_NOT_NULL(strv_find(strv_cstr(calls.lines[0]), STRV("|--config|Debug|--target|cbuild-run-tests")));
	EXPECT_NOT_NULL(strv_find(strv_cstr(calls.lines[1]), STRV("|--config|Release|--target|cbuild-run-tests")));
	EXPECT_NOT_NULL(strv_find(strv_cstr(calls.lines[2]), STRV("|CBUILD_OPEN=1|")));
	EXPECT_NOT_NULL(strv_find(strv_cstr(calls.lines[2]), STRV("|--target|cbuild-coverage")));

	calls = (commands_t){0};
	opts.targets = STRV("cov");
	EXPECT_EQ(cbuild_compile(&opts, cmake, record, &calls), 0);
	EXPECT_EQ(calls.count, 1);
	EXPECT_NOT_NULL(strv_find(strv_cstr(calls.lines[0]), STRV("|--target|cov")));

	END;
}

TEST(build_path_limits)
{
	START;

	fs_t fs;
	fs_init(&fs, 8, 1, ALLOC_STD);
	fs_mkpath(&fs, STRV_NULL, STRV("app/src"));
	char dir[C_MAX_PATH];
	mem_set(dir, 'a', sizeof(dir));
	cbuild_options_t opts = cbuild_defaults();
	opts.project = STRV("app");
	opts.build_dir = STRVN(dir, sizeof(dir));
	const gen_driver_t *driver = gen_find_param(STRV("C"));
	EXPECT_EQ(cbuild_generate(&opts, driver, &fs, DST_NONE(), DST_NONE()), 1);
	EXPECT_EQ(fs_isdir(&fs, STRV("app/tmp")), 0);
	fs_free(&fs);

	commands_t calls = {0};
	EXPECT_EQ(cbuild_compile(&opts, driver, record, &calls), 1);
	opts.generator_dir = opts.build_dir;
	opts.build_dir = STRV("tmp/build");
	EXPECT_EQ(cbuild_compile(&opts, driver, record, &calls), 1);
	EXPECT_EQ(calls.count, 0);

	END;
}

TEST(command_allocation_failure)
{
	START;

	commands_t calls = {0};
	cbuild_options_t opts = cbuild_defaults();
	const gen_driver_t *driver = gen_find_param(STRV("C"));
	const char *make[] = {"make", "all", NULL};
	mem_oom(1);
	EXPECT_EQ(cbuild_make_count(make, 2), 0);
	EXPECT_EQ(cbuild_compile(&opts, driver, record, &calls), 1);
	opts.arch = opts.config = STRV_NULL;
	opts.compile_only = 1;
	EXPECT_EQ(cbuild_compile(&opts, driver, record, &calls), 1);
	mem_oom(0);
	EXPECT_EQ(calls.count, 0);
	EXPECT_EQ(cbuild_compile(&opts, driver, record, &calls), 0);
	EXPECT_EQ(calls.count, 1);
	EXPECT_EQ(calls.commands[0], BUILD_COMPILE_CMAKE);

	END;
}

typedef struct tools_s {
	uint count;
	uint missing;
} tools_t;

static void record_tool(void *user, const char *name, int available)
{
	tools_t *tools = user;
	if (name && *name) {
		tools->count++;
	}
	tools->missing += !available;
}

TEST(check_tools)
{
	START;

	tools_t tools = {0};
	int status = cbuild_check_tools(record_tool, &tools);
#ifdef C_WIN
	EXPECT_EQ(tools.count, 3);
#else
	EXPECT_EQ(tools.count, 4);
#endif
	EXPECT_EQ(status, tools.missing != 0);
	EXPECT_EQ(cbuild_check_tools(NULL, NULL), status);
#ifndef C_WIN
	tools = (tools_t){0};
	mem_oom(1);
	status = cbuild_check_tools(record_tool, &tools);
	mem_oom(0);
	EXPECT_EQ(status, 1);
	EXPECT_EQ(tools.missing, 4);
#endif

	END;
}

#ifndef C_WIN
TEST(make_preview)
{
	START;

	const char *plan[] = {"/bin/sh", "-c",
			      "test \"$1\" = --dry-run || exit 1\n"
			      "echo CBUILD_TARGET core\n"
			      "echo compiling\n"
			      "echo CBUILD_TARGET app\n",
			      "make", NULL};
	EXPECT_EQ(cbuild_make_count(plan, 4), 2);
	const char *failed[] = {"/bin/sh", "-c", "echo CBUILD_TARGET core; exit 1", "make", NULL};
	EXPECT_EQ(cbuild_make_count(failed, 4), 0);

	END;
}
#endif

TEST(progress_lines)
{
	START;

	cbuild_output_t parser = {0};
	cbuild_line_t line = cbuild_parse_line(&parser, BUILD_COMPILE_MAKE, STRV("CBUILD_TARGET app\r\n"));
	EXPECT_EQ(line.marker, 1);
	EXPECT_EQ(strv_eq(line.target, STRV("app")), 1);
	line = cbuild_parse_line(&parser, BUILD_COMPILE_CMAKE, STRV("  2>  -- CBUILD_TARGET core\n"));
	EXPECT_EQ(strv_eq(line.target, STRV("core")), 1);
	line = cbuild_parse_line(&parser, BUILD_COMPILE_CMAKE, STRV("2>  C:\\dir\\app.vcxproj -> bin\\app.exe"));
	EXPECT_EQ(strv_eq(line.target, STRV("app")), 1);
	EXPECT_EQ(line.marker, 0);
	line = cbuild_parse_line(&parser, BUILD_COMPILE_CMAKE, STRV("[1/2] Building C object CMakeFiles/core.dir/lib.c.o"));
	EXPECT_EQ(strv_eq(line.target, STRV("core")), 1);
	line = cbuild_parse_line(&parser, BUILD_COMPILE_CMAKE, STRV("[2/2] Building C object CMakeFiles\\lib.dir\\lib.c.obj"));
	EXPECT_EQ(strv_eq(line.target, STRV("lib")), 1);
	line = cbuild_parse_line(&parser, BUILD_COMPILE_MAKE, STRV("CBUILD_TARGET not a marker"));
	EXPECT_EQ(line.marker, 0);
	EXPECT_EQ(line.target.len, 0);
	line = cbuild_parse_line(&parser, BUILD_COMPILE_MAKE, STRV("CBUILD_COVERAGE   Lines: 100.0% (2/2)\n"));
	EXPECT_EQ(strv_eq(line.summary, STRV("  Lines: 100.0% (2/2)\n")), 1);
	EXPECT_EQ(line.target.len, 0);

	END;
}

TEST(diagnostic_lines)
{
	START;

	cbuild_output_t parser = {0};
	EXPECT_EQ(cbuild_parse_line(&parser, BUILD_COMPILE_MAKE, STRV("main.c: error: syntax")).diagnostic, 1);
	EXPECT_EQ(cbuild_parse_line(&parser, BUILD_COMPILE_MAKE, STRV("   ^")).diagnostic, 1);
	EXPECT_EQ(cbuild_parse_line(&parser, BUILD_COMPILE_MAKE, STRV("main.c: warning: unused")).diagnostic, 0);
	EXPECT_EQ(cbuild_parse_line(&parser, BUILD_COMPILE_MAKE, STRV("make: *** Error 1")).diagnostic, 1);
	parser = (cbuild_output_t){0};
	cbuild_parse_line(&parser, BUILD_COMPILE_CMAKE, STRV("FAILED: app"));
	EXPECT_EQ(parser.ninja_failure, 1);
	EXPECT_EQ(cbuild_parse_line(&parser, BUILD_COMPILE_CMAKE, STRV("error: bad source")).diagnostic, 0);
	EXPECT_EQ(cbuild_ninja_failure(STRV("[note]"), 1), 1);
	EXPECT_EQ(cbuild_ninja_failure(STRV("ninja: build stopped: failed"), 1), 0);
	cbuild_parse_line(&parser, BUILD_COMPILE_CMAKE, STRV("[2/4] Building"));
	EXPECT_EQ(parser.ninja_failure, 0);
	EXPECT_EQ(parser.saw_ninja_failure, 1);

	END;
}

STEST(build_api)
{
	SSTART;
	RUN(generate_project);
	RUN(make_commands);
	RUN(cmake_commands);
	RUN(build_path_limits);
	RUN(command_allocation_failure);
	RUN(check_tools);
#ifndef C_WIN
	RUN(make_preview);
#endif
	RUN(progress_lines);
	RUN(diagnostic_lines);
	SEND;
}
