#include "proj_load.h"
#include "proj_view.h"

#include "mem.h"
#include "test.h"
#include "test_alloc.h"

typedef struct walk_s {
	char trace[256];
	size_t len;
} walk_t;

static void visit(void *user, const target_view_t *target, uint depth, int repeated)
{
	walk_t *walk = user;
	walk->len += dputf(DST_BUFN(walk->trace + walk->len, sizeof(walk->trace) - walk->len),
			   "%u:%.*s%s ",
			   depth,
			   (int)target->name.len,
			   target->name.data,
			   repeated ? "*" : "");
}

TEST(view_graph)
{
	START;

	fs_t fs;
	fs_init(&fs, 8, 1, ALLOC_STD);
	fs_mkpath(&fs, STRV_NULL, STRV("app/src"));
	fs_mkpath(&fs, STRV_NULL, STRV("app/test"));
	fs_mkpath(&fs, STRV_NULL, STRV("app/drivers"));

	proj_t proj;
	EXPECT_EQ(proj_load(&proj, &fs, STRV("app"), CONFIG_FS_OFFLINE, ALLOC_STD, DST_NONE(), DST_NONE()), 0);
	EXPECT_EQ(fs_isdir(&fs, STRV("app/tmp")), 0);
	fs_free(&fs);

	EXPECT_EQ(proj_validate(&proj, DST_NONE()), 0);
	proj_view_t view;
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE()), 0);
	EXPECT_EQ(view.count, 3);
	EXPECT_NULL(proj_view_find(&view, STRV("test")));
	EXPECT_NULL(proj_view_find(&view, STRV("app:other")));
	const target_view_t *test = proj_view_find(&view, STRV("app:test"));
	EXPECT_NOT_NULL(test);
	if (test) {
		EXPECT_EQ(test->dep_count, 2);
		EXPECT_STR(test->type, "test");
		EXPECT_STR(test->source.data, "test");
		if (test->dep_count == 2) {
			EXPECT_PTR(test->deps[0], proj_view_find(&view, STRV("app:app")));
			EXPECT_PTR(test->deps[1], proj_view_find(&view, STRV("app:drivers")));
			EXPECT_EQ(test->deps[0]->dependent_count, 1);
			if (test->deps[0]->dependent_count) {
				EXPECT_PTR(test->deps[0]->dependents[0], test);
			}
		}
	}
	char json[1024];
	EXPECT_EQ(proj_view_json(&view, DST_BUF(json)), 0);
	EXPECT_NOT_NULL(strv_find(strv_cstr(json), STRV("\"dependencies\": [\"app:app\", \"app:drivers\"]")));
	EXPECT_NOT_NULL(strv_find(strv_cstr(json), STRV("\"output\": null")));
	EXPECT_EQ(proj_view_json(&view, DST_BUFN(json, 4)), 1);

	walk_t first = {0}, second = {0};
	EXPECT_EQ(proj_view_walk(&view, visit, &first), 0);
	EXPECT_EQ(proj_view_walk(&view, visit, &second), 0);
	EXPECT_STR(first.trace, "0:test 1:app 1:drivers ");
	EXPECT_STR(second.trace, first.trace);
	proj_view_free(&view);
	proj_free(&proj);

	END;
}

TEST(view_partial)
{
	START;

	fs_t fs;
	fs_init(&fs, 8, 1, ALLOC_STD);
	fs_mkpath(&fs, STRV_NULL, STRV("app/src"));
	void *file;
	fs_open(&fs, STRV("app/build.cfg"), "w", &file);
	fs_writes(&fs,
		  file,
		  STRV("ext:\n\"https://example.invalid/math.git\"\n\"https://example.invalid/io.git\"\n\ndeps = [math:core, io]\n"));
	fs_close(&fs, file);
	proj_t proj;
	EXPECT_EQ(proj_load(&proj, &fs, STRV("app"), CONFIG_FS_OFFLINE, ALLOC_STD, DST_NONE(), DST_NONE()), 0);
	EXPECT_EQ(fs_isdir(&fs, STRV("app/tmp")), 0);
	fs_free(&fs);

	char buf[1024] = {0};
	EXPECT_EQ(proj_validate(&proj, DST_BUF(buf)), 1);
	EXPECT_NOT_NULL(strv_find(strv_cstr(buf), STRV("tmp/ext/math")));
	EXPECT_NOT_NULL(strv_find(strv_cstr(buf), STRV("tmp/ext/io")));
	proj_view_t view;
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE()), 0);
	EXPECT_EQ(proj_view_json(&view, DST_BUF(buf)), 0);
	EXPECT_NOT_NULL(strv_find(strv_cstr(buf), STRV("\"unresolved\": [\"math:core\", \"io\"]")));
	proj_view_free(&view);
	proj_free(&proj);

	END;
}

TEST(view_uncached_project)
{
	START;

	fs_t fs;
	fs_init(&fs, 8, 1, ALLOC_STD);
	fs_mkdir(&fs, STRV("app"));
	void *file;
	EXPECT_EQ(fs_open(&fs, STRV("app/build.cfg"), "w", &file), 0);
	fs_writes(&fs, file, STRV("ext:\n\"https://example.invalid/math.git\"\n\n"));
	fs_close(&fs, file);
	proj_t proj;
	EXPECT_EQ(proj_load(&proj, &fs, STRV("app"), CONFIG_FS_OFFLINE, ALLOC_STD, DST_NONE(), DST_NONE()), 0);
	fs_free(&fs);

	EXPECT_EQ(proj_validate(&proj, DST_NONE()), 1);
	proj_view_t view;
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE()), 0);
	EXPECT_EQ(view.count, 0);
	walk_t walk = {0};
	EXPECT_EQ(proj_view_walk(&view, visit, &walk), 0);
	EXPECT_EQ(walk.len, 0);
	char json[256] = {0};
	EXPECT_EQ(proj_view_json(&view, DST_BUF(json)), 0);
	EXPECT_NOT_NULL(strv_find(strv_cstr(json), STRV("\"missing\": [\"math\"], \"targets\": [\n\n]")));
	proj_view_free(&view);
	proj_free(&proj);

	END;
}

TEST(view_external_output)
{
	START;

	proj_t proj;
	proj_init(&proj, 1, 1, ALLOC_STD);
	uint pkg;
	pkg_t *package = proj_add_pkg(&proj, &pkg);
	proj_set_str(&proj, package->strs + PKG_STR_NAME, STRV("math"));
	target_t *target = proj_add_target(&proj, pkg, NULL);
	target->type	 = TARGET_TYPE_EXT;
	proj_set_str(&proj, target->strs + TGT_STR_NAME, STRV("core"));
	proj_set_str(&proj, target->strs + TGT_STR_OUT, STRV("lib/${ARCH}/${CONFIG}"));

	proj_view_t view;
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("x64"), STRV("Release"), DST_NONE()), 0);
	EXPECT_EQ(view.targets[0]->output.len, 0);
	proj_view_free(&view);

	proj_set_str(&proj, target->strs + TGT_STR_TGT, STRV("${PN}-${TN}${EXT_LIB}"));
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("x64"), STRV("Release"), DST_NONE()), 0);
#ifdef C_WIN
	EXPECT_EQ(strv_eq(STRVS(view.targets[0]->output), STRV("lib/x64/Release/math-core.lib")), 1);
#else
	EXPECT_EQ(strv_eq(STRVS(view.targets[0]->output), STRV("lib/x64/Release/math-core.a")), 1);
#endif
	proj_view_free(&view);
	proj_free(&proj);

	END;
}

TEST(view_output_growth_failure)
{
	START;

	proj_t proj;
	proj_init(&proj, 1, 1, ALLOC_STD);
	uint pkg;
	pkg_t *package = proj_add_pkg(&proj, &pkg);
	proj_set_str(&proj, package->strs + PKG_STR_NAME, STRV("example"));
	target_t *target = proj_add_target(&proj, pkg, NULL);
	target->type	 = TARGET_TYPE_EXT;
	target->out_type = TARGET_TGT_TYPE_LIB;

	char dir[127];
	mem_set(dir, 'd', sizeof(dir));
	EXPECT_EQ(proj_set_str(&proj, target->strs + TGT_STR_OUT, STRVN(dir, sizeof(dir))), 0);
	EXPECT_EQ(proj_set_str(&proj, target->strs + TGT_STR_TGT, STRV("${PN}")), 0);
	str_t expected = strf("%.*s/example", (int)sizeof(dir), dir);

	proj_view_t view;
	mem_stats_t stats = {0};
	mem_stats_scope_t scope;
	mem_stats_scope_enter(&scope, &stats);
	int ret	     = proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE());
	size_t calls = stats.allocs + stats.reallocs;
	EXPECT_EQ(ret, 0);
	if (!ret) {
		EXPECT_EQ(strv_eq(STRVS(view.targets[0]->output), STRVS(expected)), 1);
		proj_view_free(&view);
	}
	EXPECT_EQ(stats.mem, 0);

	for (size_t i = 1; i <= calls; i++) {
		mem_oom_at(i);
		ret = proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE());
		mem_oom_at(0);
		EXPECT_EQ(ret, 1);
		EXPECT_NULL(view.nodes);
		EXPECT_NULL(view.targets);
		EXPECT_EQ(stats.mem, 0);
		proj_view_free(&view);
	}
	mem_stats_scope_leave(&scope);

	EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE()), 0);
	proj_view_free(&view);
	str_free(&expected);
	proj_free(&proj);

	END;
}

TEST(view_shared)
{
	START;

	proj_t proj;
	proj_init(&proj, 1, 3, ALLOC_STD);
	uint pkg;
	pkg_t *package = proj_add_pkg(&proj, &pkg);
	proj_set_str(&proj, package->strs + PKG_STR_NAME, STRV("lib"));
	proj_set_str(&proj, proj.name, STRV("a\"b\\c\t"));
	strv_t names[] = {STRV("z"), STRV("lib"), STRV("a")};
	for (uint i = 0; i < 3; i++) {
		target_t *target = proj_add_target(&proj, pkg, NULL);
		target->type	 = TARGET_TYPE_LIB;
		proj_set_str(&proj, target->strs + TGT_STR_NAME, names[i]);
	}
	proj_add_dep(&proj, 0, 1);
	proj_add_dep(&proj, 2, 1);

	proj_view_t view;
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE()), 0);
	const target_view_t *lib = proj_view_find(&view, STRV("lib:lib"));
	EXPECT_NOT_NULL(lib);
	EXPECT_EQ(lib ? lib->dependent_count : 0, 2);
	if (lib && lib->dependent_count == 2) {
		EXPECT_PTR(lib->dependents[0], proj_view_find(&view, STRV("lib:a")));
		EXPECT_PTR(lib->dependents[1], proj_view_find(&view, STRV("lib:z")));
	}
	char json[1024] = {0};
	EXPECT_EQ(proj_view_json(&view, DST_BUF(json)), 0);
	EXPECT_NOT_NULL(strv_find(strv_cstr(json), STRV("\"project\": \"a\\\"b\\\\c\\u0009\"")));
	walk_t trace = {0};
	EXPECT_EQ(proj_view_walk(&view, visit, &trace), 0);
	EXPECT_STR(trace.trace, "0:a 1:lib 0:z 1:lib* ");
	proj_view_free(&view);
	proj_free(&proj);

	END;
}

TEST(view_errors)
{
	START;

	proj_t proj;
	fs_t fs;
	fs_init(&fs, 8, 1, ALLOC_STD);
	EXPECT_EQ(proj_load(NULL, &fs, STRV_NULL, CONFIG_FS_OFFLINE, ALLOC_STD, DST_NONE(), DST_NONE()), 1);
	EXPECT_EQ(proj_load(&proj, &fs, STRV("missing"), CONFIG_FS_OFFLINE, ALLOC_STD, DST_NONE(), DST_NONE()), 1);
	fs_free(&fs);
	proj_init(&proj, 1, 1, ALLOC_STD);
	proj_view_t view;
	EXPECT_EQ(proj_validate(NULL, DST_NONE()), 1);
	EXPECT_EQ(proj_validate(&proj, DST_NONE()), 1);
	EXPECT_EQ(proj_view_init(NULL, &proj, STRV("host"), STRV("Debug"), DST_NONE()), 1);
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("A B"), DST_NONE()), 1);
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("$x"), STRV("Debug"), DST_NONE()), 1);
	EXPECT_EQ(proj_view_json(&view, DST_NONE()), 1);
	EXPECT_EQ(proj_view_walk(&view, NULL, NULL), 1);
	proj_view_free(&view);

	uint pkg;
	proj_add_pkg(&proj, &pkg);
	target_t *target = proj_add_target(&proj, pkg, NULL);
	char errors[128] = {0};
	EXPECT_EQ(proj_validate(&proj, DST_BUF(errors)), 1);
	EXPECT_NOT_NULL(strv_find(strv_cstr(errors), STRV("Missing output type")));
	target->type = __TARGET_TYPE_MAX;
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE()), 1);
	target->type = TARGET_TYPE_EXE;
	mem_oom(1);
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE()), 1);
	mem_oom(0);
	proj_view_free(&view);
	proj_free(&proj);

	END;
}

TEST(view_source_limit)
{
	START;

	proj_t proj;
	proj_init(&proj, 1, 1, ALLOC_STD);
	uint pkg;
	pkg_t *package = proj_add_pkg(&proj, &pkg);
	proj_set_str(&proj, package->strs + PKG_STR_PATH, STRV("pkgs/app"));
	target_t *target = proj_add_target(&proj, pkg, NULL);
	target->type	 = TARGET_TYPE_EXE;
	char src[C_MAX_PATH];
	mem_set(src, 's', sizeof(src));
	EXPECT_EQ(proj_set_str(&proj, target->strs + TGT_STR_SRC, STRVN(src, sizeof(src))), 0);
	proj_view_t view;
	char error[64] = {0};
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_BUF(error)), 1);
	EXPECT_STR(error, "Source path too long\n");
	EXPECT_NULL(view.targets);
	EXPECT_NULL(view.nodes);
	proj_free(&proj);

	END;
}

TEST(view_allocation_failure)
{
	START;

	test_alloc_slot_t slots[TEST_ALLOC_SLOTS(16384)];
	test_alloc_t pool;
	alloc_t alloc = test_alloc_init(&pool, slots, sizeof(slots) / sizeof(*slots))->alloc;
	proj_t proj;
	proj_init(&proj, 1, 1, alloc);
	uint pkg, id;
	proj_add_pkg(&proj, &pkg);
	target_t *target = proj_add_target(&proj, pkg, &id);
	target->type	 = TARGET_TYPE_EXE;
	EXPECT_EQ(proj_add_unresolved(&proj, id, STRV("math")), 0);
	EXPECT_EQ(proj_add_unresolved(&proj, id, STRV("io")), 0);
	EXPECT_EQ(proj_add_unresolved(&proj, id, STRV("util")), 0);

	proj_view_t view;
	mem_oom(1);
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE()), 1);
	mem_oom(0);
	EXPECT_NULL(view.nodes);
	EXPECT_NULL(view.targets);

	size_t start = pool.calls;
	EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE()), 0);
	size_t calls = pool.calls - start;
	EXPECT_EQ(view.targets[0]->unresolved.cnt, 3);
	walk_t walk = {0};
	mem_oom(1);
	EXPECT_EQ(proj_view_walk(&view, visit, &walk), 1);
	mem_oom(0);
	EXPECT_EQ(walk.len, 0);
	EXPECT_EQ(proj_view_walk(&view, visit, &walk), 0);
	EXPECT(walk.len > 0);
	proj_view_free(&view);

	size_t live = pool.live_bytes;
	for (size_t i = 1; i <= calls; i++) {
		pool.fail_at = pool.calls + i;
		EXPECT_EQ(proj_view_init(&view, &proj, STRV("host"), STRV("Debug"), DST_NONE()), 1);
		EXPECT_NULL(view.targets);
		EXPECT_NULL(view.nodes);
		EXPECT_EQ(pool.live_bytes, live);
	}
	proj_free(&proj);
	EXPECT(test_alloc_clean(&pool));

	END;
}

TEST(load_current_directory)
{
	START;

	fs_t fs;
	fs_init(&fs, 8, 1, ALLOC_STD);
	EXPECT_EQ(fs_mkdir(&fs, STRV(".")), 0);
	EXPECT_EQ(fs_mkdir(&fs, STRV("./src")), 0);
	proj_t proj;
	EXPECT_EQ(proj_load(&proj, &fs, STRV("."), CONFIG_FS_OFFLINE, ALLOC_STD, DST_NONE(), DST_NONE()), 0);
	EXPECT_EQ(proj.targets.cnt, 1);
	EXPECT_EQ(fs_isdir(&fs, STRV("./tmp")), 0);
	proj_free(&proj);
	fs_free(&fs);

	END;
}

TEST(load_failure)
{
	START;

	fs_t fs;
	fs_init(&fs, 8, 1, ALLOC_STD);
	fs_mkpath(&fs, STRV_NULL, STRV("app/src"));
	static test_alloc_slot_t slots[TEST_ALLOC_SLOTS(1024 * 1024)];
	test_alloc_t pool;
	alloc_t alloc = test_alloc_init(&pool, slots, sizeof(slots) / sizeof(*slots))->alloc;
	proj_t proj;
	EXPECT_EQ(proj_load(&proj, &fs, STRV("app"), CONFIG_FS_OFFLINE, alloc, DST_NONE(), DST_NONE()), 0);
	size_t calls = pool.calls;
	proj_free(&proj);
	EXPECT(test_alloc_clean(&pool));

	for (size_t i = 1; i <= calls; i++) {
		pool.fail_at = pool.calls + i;
		EXPECT_EQ(proj_load(&proj, &fs, STRV("app"), CONFIG_FS_OFFLINE, alloc, DST_NONE(), DST_NONE()), 1);
		EXPECT(test_alloc_clean(&pool));
	}
	fs_free(&fs);

	END;
}

TEST(load_invalid_config)
{
	START;

	fs_t fs;
	fs_init(&fs, 8, 1, ALLOC_STD);
	fs_mkpath(&fs, STRV_NULL, STRV("app/src"));
	proj_t proj;
	void *file;
	fs_open(&fs, STRV("app/build.cfg"), "w", &file);
	fs_writes(&fs, file, STRV("deps = [\n"));
	fs_close(&fs, file);
	EXPECT_EQ(proj_load(&proj, &fs, STRV("app"), CONFIG_FS_OFFLINE, ALLOC_STD, DST_NONE(), DST_NONE()), 1);
	fs_open(&fs, STRV("app/build.cfg"), "w", &file);
	fs_writes(&fs, file, STRV("deps = []\n"));
	fs_close(&fs, file);
	char report[8192] = {0};
	EXPECT_EQ(proj_load(&proj, &fs, STRV("app"), CONFIG_FS_OFFLINE, ALLOC_STD, DST_BUF(report), DST_NONE()), 0);
	EXPECT_NOT_NULL(strv_find(strv_cstr(report), STRV("app")));
	proj_free(&proj);
	fs_free(&fs);

	END;
}

STEST(proj_view)
{
	SSTART;
	RUN(view_graph);
	RUN(view_partial);
	RUN(view_uncached_project);
	RUN(view_external_output);
	RUN(view_output_growth_failure);
	RUN(view_shared);
	RUN(view_errors);
	RUN(view_source_limit);
	RUN(view_allocation_failure);
	RUN(load_current_directory);
	RUN(load_failure);
	RUN(load_invalid_config);
	SEND;
}
