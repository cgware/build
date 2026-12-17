#include "config_fs.h"

#include "log.h"
#include "mem.h"
#include "mod_base.h"
#include "path.h"
#include "print.h"
#include "proj_cfg.h"
#include "test.h"
#include "test_alloc.h"

typedef struct fail_alloc_ctx_s {
	uint fail_at;
	uint cnt;
} fail_alloc_ctx_t;

static void *fail_realloc_alloc(alloc_t *alloc, size_t size)
{
	return alloc_alloc_std(alloc, size);
}

static int fail_realloc_realloc(alloc_t *alloc, void **ptr, size_t *old_size, size_t new_size)
{
	fail_alloc_ctx_t *ctx = alloc->priv;

	if (ctx && ctx->fail_at && ++ctx->cnt == ctx->fail_at) {
		return 1;
	}

	return alloc_realloc_std(alloc, ptr, old_size, new_size);
}

static void fail_realloc_free(alloc_t *alloc, void *ptr, size_t size)
{
	alloc_free_std(alloc, ptr, size);
}

static void mods_init(config_schema_t *schema)
{
	for (driver_t *i = DRIVER_START; i < DRIVER_END; i++) {
		if (i->type != DRIVER_TYPE_MOD) {
			continue;
		}

		mod_t *mod = i->data;
		if (mod->init) {
			mod->init(mod, 2, schema, ALLOC_STD);
		}
	}
}

static void mods_free(void)
{
	for (driver_t *i = DRIVER_START; i < DRIVER_END; i++) {
		if (i->type != DRIVER_TYPE_MOD) {
			continue;
		}

		mod_t *mod = i->data;
		if (mod->free) {
			mod->free(mod);
		}
	}
}

static mod_t *find_mod(strv_t name)
{
	for (driver_t *i = DRIVER_START; i < DRIVER_END; i++) {
		if (i->type != DRIVER_TYPE_MOD) {
			continue;
		}

		mod_t *mod = i->data;
		if (strv_eq(mod->name, name)) {
			return mod;
		}
	}

	return NULL;
}

static int invalid_kind_config_fs(mod_t *mod, config_t *config, config_t *tmp, const config_schema_t *schema, registry_t *registry,
				  config_sync_plan_t *plan, fs_t *fs, strv_t proj_path, strv_t cur_path, strv_t name, str_t *buf,
				  alloc_t alloc, dst_t dst)
{
	(void)mod;
	(void)config;
	(void)tmp;
	(void)schema;
	(void)registry;
	(void)fs;
	(void)proj_path;
	(void)cur_path;
	(void)name;
	(void)buf;
	(void)alloc;
	(void)dst;

	config_sync_item_t *item = arr_add(&plan->items, NULL);
	if (item == NULL) {
		return 1;
	}

	item->kind = CONFIG_SYNC_KIND_UNKNOWN;
	item->uri  = -1;
	item->path = -1;
	item->name = -1;

	return 0;
}

typedef struct ext_fixture_s {
	strv_t uri;
	uint count;
} ext_fixture_t;

static int ext_config_fs(mod_t *mod, config_t *config, config_t *tmp, const config_schema_t *schema, registry_t *registry,
			 config_sync_plan_t *plan, fs_t *fs, strv_t proj_path, strv_t cur_path, strv_t name, str_t *buf, alloc_t alloc,
			 dst_t dst)
{
	(void)config;
	(void)tmp;
	(void)schema;
	(void)registry;
	(void)fs;
	(void)proj_path;
	(void)cur_path;
	(void)name;
	(void)buf;
	(void)alloc;
	(void)dst;

	const ext_fixture_t *ext = mod->priv;
	for (uint i = 0; i < ext->count; i++) {
		if (config_sync_plan_add_ext(plan, ext->uri, STRV("r"))) {
			return 1;
		}
	}
	return 0;
}

static int ext_str_full_config_fs(mod_t *mod, config_t *config, config_t *tmp, const config_schema_t *schema, registry_t *registry,
				  config_sync_plan_t *plan, fs_t *fs, strv_t proj_path, strv_t cur_path, strv_t name, str_t *buf,
				  alloc_t alloc, dst_t dst)
{
	(void)mod;
	(void)config;
	(void)tmp;
	(void)schema;
	(void)registry;
	(void)fs;
	(void)proj_path;
	(void)cur_path;
	(void)name;
	(void)buf;
	(void)alloc;
	(void)dst;

	if (config_sync_plan_add_ext(plan, STRV("u"), STRV("r"))) {
		return 1;
	}

	plan->strs.off.cnt = plan->strs.off.cap;

	return 0;
}

typedef struct clone_mock_s {
	const char *const *expected;
	FILE *output;
	int calls;
	int code;
	cerr_t error;
} clone_mock_t;

static cerr_t mock_clone(void *ctx, const char *const argv[], cproc_output_fn read_output, void *user, int *exit_code)
{
	clone_mock_t *mock = ctx;
	mock->calls++;
	if (mock->expected) {
		size_t i = 0;
		for (; mock->expected[i]; i++) {
			if (!strv_eq(strv_cstr(argv[i]), strv_cstr(mock->expected[i]))) {
				return CERR_VAL;
			}
		}
		if (argv[i]) {
			return CERR_VAL;
		}
	}
	*exit_code = mock->code;
	return mock->output ? read_output(mock->output, user) : mock->error;
}

typedef struct config_fs_ctx_s {
	config_schema_t schema;
	registry_t registry;
	config_t config;
	config_t tmp;
	fs_t fs;
	proc_t proc;
	clone_mock_t clone;
	dst_t errors;
	str_t buf;
} config_fs_ctx_t;

static void config_fs_ctx_init(config_fs_ctx_t *ctx)
{
	config_schema_init(&ctx->schema, 16, ALLOC_STD);
	mod_base_init(0, &ctx->schema, ALLOC_STD);
	mods_init(&ctx->schema);
	registry_init(&ctx->registry, 4, ALLOC_STD);
	config_init(&ctx->config, 8, ALLOC_STD);
	config_init(&ctx->tmp, 8, ALLOC_STD);
	fs_init(&ctx->fs, 8, 1, ALLOC_STD);
	proc_init(&ctx->proc, 0, 1, ALLOC_STD);
	ctx->proc.run_capture = mock_clone;
	ctx->proc.run_ctx     = &ctx->clone;
	ctx->buf	      = strz(512);
}

static void config_fs_ctx_free(config_fs_ctx_t *ctx)
{
	str_free(&ctx->buf);
	proc_free(&ctx->proc);
	fs_free(&ctx->fs);
	config_free(&ctx->tmp);
	config_free(&ctx->config);
	registry_free(&ctx->registry);
	mods_free();
	config_schema_free(&ctx->schema);
}

static int write_ext(fs_t *fs, strv_t cfg, strv_t entry)
{
	void *f;
	if (fs_open(fs, cfg, "w", &f)) {
		return 1;
	}
	int ret = fs_writes(fs, f, STRV("ext:\n\"")) || fs_writes(fs, f, entry) || fs_writes(fs, f, STRV("\"\n\n"));
	return fs_close(fs, f) || ret;
}

static int load_config(config_fs_ctx_t *ctx, strv_t project, strv_t dir, strv_t name, config_fs_mode_t mode, alloc_t alloc)
{
	return config_fs(&ctx->config,
			 &ctx->tmp,
			 &ctx->schema,
			 &ctx->registry,
			 &ctx->fs,
			 &ctx->proc,
			 project,
			 dir,
			 name,
			 mode,
			 &ctx->buf,
			 alloc,
			 ctx->errors);
}

TEST(config_fs_offline_cached)
{
	START;

	config_fs_ctx_t ctx = {0};
	config_fs_ctx_init(&ctx);
	EXPECT_EQ(fs_mkpath(&ctx.fs, STRV_NULL, STRV("app/tmp/ext/math/src")), 0);
	EXPECT_EQ(write_ext(&ctx.fs, STRV("app/build.cfg"), STRV("https://example.org/math.git")), 0);

	EXPECT_EQ(load_config(&ctx, STRV("app"), STRV_NULL, STRV("app"), CONFIG_FS_OFFLINE, ALLOC_STD), 0);
	EXPECT_EQ(ctx.config.missing.off.cnt, 0);
	EXPECT_EQ(ctx.registry.pkgs.cnt, 1);
	EXPECT_EQ(strv_eq(registry_get_pkg(&ctx.registry, 0), STRV("math")), 1);
	EXPECT_EQ(ctx.clone.calls, 0);
	EXPECT_EQ(fs_isfile(&ctx.fs, STRV("app/tmp/.gitignore")), 0);

	config_fs_ctx_free(&ctx);
	END;
}

TEST(config_fs_offline_missing)
{
	START;

	config_fs_ctx_t ctx = {0};
	config_fs_ctx_init(&ctx);
	EXPECT_EQ(fs_mkpath(&ctx.fs, STRV_NULL, STRV("app/src")), 0);
	void *file;
	EXPECT_EQ(fs_open(&ctx.fs, STRV("app/build.cfg"), "w", &file), 0);
	EXPECT_EQ(fs_writes(&ctx.fs,
			    file,
			    STRV("ext:\n\"https://example.org/math.git\"\n\"https://example.org/math.git\"\n\n"
				 "deps = [math:core, helper]\n")),
		  0);
	EXPECT_EQ(fs_close(&ctx.fs, file), 0);

	EXPECT_EQ(load_config(&ctx, STRV("app"), STRV_NULL, STRV("app"), CONFIG_FS_OFFLINE, ALLOC_STD), 0);
	EXPECT_EQ(ctx.config.missing.off.cnt, 1);
	EXPECT_EQ(strv_eq(strbuf_get(&ctx.config.missing, 0), STRV("math")), 1);
	EXPECT_EQ(ctx.clone.calls, 0);
	EXPECT_EQ(fs_isdir(&ctx.fs, STRV("app/tmp")), 0);

	proj_t proj = {0};
	EXPECT_PTR(proj_init(&proj, 1, 1, ALLOC_STD), &proj);
	EXPECT_EQ(proj_cfg(&proj, &ctx.config, &ctx.schema, &ctx.registry), 0);
	const target_t *target = proj_find_target(&proj, 0, STRV("app"), NULL);
	EXPECT(target && !target->has_deps && target->has_unresolved);
	if (target && target->has_unresolved) {
		const uint *first  = list_get_at(&proj.lists, target->unresolved, 0, NULL);
		const uint *second = list_get_at(&proj.lists, target->unresolved, 1, NULL);
		EXPECT(first && strv_eq(proj_get_str(&proj, *first), STRV("math:core")));
		EXPECT(second && strv_eq(proj_get_str(&proj, *second), STRV("helper")));
	}

	proj_free(&proj);
	config_fs_ctx_free(&ctx);
	END;
}

TEST(config_fs_offline_init_failure)
{
	START;

	test_alloc_slot_t slots[TEST_ALLOC_SLOTS(2048)];
	test_alloc_t pool;
	for (size_t i = 1; i <= 2; i++) {
		config_fs_ctx_t ctx = {0};
		config_fs_ctx_init(&ctx);
		alloc_t alloc = test_alloc_init(&pool, slots, sizeof(slots) / sizeof(*slots))->alloc;
		pool.fail_at  = i;
		EXPECT_EQ(load_config(&ctx, STRV_NULL, STRV_NULL, STRV("app"), CONFIG_FS_OFFLINE, alloc), 1);
		config_fs_ctx_free(&ctx);
		EXPECT(test_alloc_clean(&pool));
	}

	END;
}

TEST(config_fs_local_nested)
{
	START;

	config_fs_ctx_t ctx = {0};
	config_fs_ctx_init(&ctx);
	EXPECT_EQ(fs_mkpath(&ctx.fs, STRV_NULL, STRV("app/vendor/math/src")), 0);
	EXPECT_EQ(fs_mkpath(&ctx.fs, STRV_NULL, STRV("app/pkgs/tool")), 0);
	EXPECT_EQ(write_ext(&ctx.fs, STRV("app/pkgs/tool/build.cfg"), STRV("../.././vendor//math/")), 0);
	EXPECT_EQ(write_ext(&ctx.fs, STRV("app/vendor/math/build.cfg"), STRV("../..")), 0);

	EXPECT_EQ(load_config(&ctx, STRV("app"), STRV_NULL, STRV("app"), 0, ALLOC_STD), 0);
	EXPECT_EQ(ctx.registry.pkgs.cnt, 1);
	EXPECT_EQ(strv_eq(registry_get_pkg(&ctx.registry, 0), STRV("math")), 1);
	char out[512] = {0};
	config_print(&ctx.config, &ctx.schema, &ctx.registry, DST_BUF(out));
	EXPECT_STR(out,
		   "pkgs += math\n"
		   "math:path ?= vendor" SEP "math\n"
		   "math:tgts += math\n"
		   "math:math:type = 2\n"
		   "math:math:src = src\n"
		   "math:math:inc = include\n"
		   "math:math:incs_priv = src\n");
	EXPECT_EQ(ctx.clone.calls, 0);

	config_fs_ctx_free(&ctx);
	END;
}

TEST(config_fs_local_absolute)
{
	START;

	config_fs_ctx_t ctx = {0};
	config_fs_ctx_init(&ctx);
	EXPECT_EQ(fs_mkdir(&ctx.fs, STRV("app")), 0);
	EXPECT_EQ(fs_mkdir(&ctx.fs, STRV(SEP "math")), 0);
	EXPECT_EQ(fs_mkdir(&ctx.fs, STRV(SEP "math" SEP "src")), 0);
	EXPECT_EQ(write_ext(&ctx.fs, STRV("app/build.cfg"), STRV("/math")), 0);

	EXPECT_EQ(load_config(&ctx, STRV("app"), STRV_NULL, STRV("app"), 0, ALLOC_STD), 0);
	EXPECT_EQ(ctx.registry.pkgs.cnt, 1);
	EXPECT_EQ(strv_eq(registry_get_pkg(&ctx.registry, 0), STRV("math")), 1);
	EXPECT_EQ(ctx.clone.calls, 0);
	EXPECT_EQ(fs_isdir(&ctx.fs, STRV("app/tmp/ext")), 0);

	proj_t proj = {0};
	proj_init(&proj, 1, 1, ALLOC_STD);
	EXPECT_EQ(proj_cfg(&proj, &ctx.config, &ctx.schema, &ctx.registry), 0);
	const pkg_t *pkg = proj_find_pkg(&proj, STRV("math"), NULL);
	EXPECT_NOT_NULL(pkg);
	if (pkg) {
		EXPECT_EQ(strv_eq(proj_get_str(&proj, pkg->strs + PKG_STR_PATH), STRV("local" SEP "math")), 1);
		EXPECT_EQ(strv_eq(proj_get_str(&proj, pkg->strs + PKG_STR_SOURCE_DIR), STRV(SEP "math")), 1);
	}
	proj_free(&proj);

	config_fs_ctx_free(&ctx);
	END;
}

TEST(config_fs_local_missing)
{
	START;

	config_fs_ctx_t ctx = {0};
	config_fs_ctx_init(&ctx);
	EXPECT_EQ(fs_mkdir(&ctx.fs, STRV(SEP "app")), 0);
	EXPECT_EQ(write_ext(&ctx.fs, STRV(SEP "app" SEP "build.cfg"), STRV("./missing")), 0);
	char error[128] = {0};
	int sink	= log_add_output(DST_BUF(error), LOG_ERROR, 0, 0);
	EXPECT_EQ(load_config(&ctx, STRV(SEP "app"), STRV_NULL, STRV("app"), 0, ALLOC_STD), 1);
	EXPECT_EQ(log_remove_callback(sink), 0);
	EXPECT_STR(error, "local dependency directory not found: '" SEP "app" SEP "missing'\n");
	EXPECT_EQ(ctx.registry.pkgs.cnt, 0);
	EXPECT_EQ(ctx.clone.calls, 0);
	EXPECT_EQ(fs_isdir(&ctx.fs, STRV(SEP "app" SEP "tmp")), 0);

	config_fs_ctx_free(&ctx);
	END;
}

TEST(config_fs_local_path_too_long)
{
	START;

	config_fs_ctx_t ctx = {0};
	config_fs_ctx_init(&ctx);
	char name[C_MAX_PATH] = {0};
	mem_set(name, 'x', sizeof(name));
	EXPECT_EQ(fs_mkdir(&ctx.fs, STRV("app")), 0);
	// The first entry exceeds the input limit. The second fits until joined to the project path.
	strv_t names[] = {STRVN(name, sizeof(name)), STRVN(name, sizeof(name) - 1)};
	for (size_t i = 0; i < sizeof(names) / sizeof(*names); i++) {
		EXPECT_EQ(write_ext(&ctx.fs, STRV("app/build.cfg"), names[i]), 0);
		char error[C_MAX_PATH + 64] = {0};
		char expected[sizeof(error)];
		c_sprintf(expected, sizeof(expected), 0, "invalid local dependency path: '%.*s'\n", (int)names[i].len, names[i].data);
		int sink = log_add_output(DST_BUF(error), LOG_ERROR, 0, 0);
		EXPECT_EQ(load_config(&ctx, STRV("app"), STRV_NULL, STRV("app"), 0, ALLOC_STD), 1);
		EXPECT_EQ(log_remove_callback(sink), 0);
		EXPECT_STR(error, expected);
		EXPECT_EQ(ctx.registry.pkgs.cnt, 0);
		EXPECT_EQ(ctx.clone.calls, 0);
	}

	config_fs_ctx_free(&ctx);
	END;
}

static int oom_after_queue_growth(alloc_t *alloc, void **ptr, size_t *old_size, size_t new_size)
{
	int ret = alloc_realloc_std(alloc, ptr, old_size, new_size);
	if (ret == 0) {
		mem_oom(1);
	}
	return ret;
}

TEST(config_fs_dir_snapshot_oom)
{
	START;

	config_fs_ctx_t ctx = {0};
	config_fs_ctx_init(&ctx);
	// Enqueuing a long directory grows the string pool before the drivers receive their snapshot.
	char dir[C_MAX_PATH - 1];
	mem_set(dir, 'd', sizeof(dir));
	alloc_t alloc = ALLOC_STD;
	alloc.realloc = oom_after_queue_growth;
	int ret	      = load_config(&ctx, STRV_NULL, STRVN(dir, sizeof(dir)), STRVN(dir, sizeof(dir)), 0, alloc);
	mem_oom(0);
	EXPECT_EQ(ret, 1);
	EXPECT_EQ(ctx.config.vals.cnt, 0);
	EXPECT_EQ(ctx.clone.calls, 0);

	config_fs_ctx_free(&ctx);
	END;
}

TEST(config_fs_local_project_path_limit)
{
	START;

	config_fs_ctx_t ctx = {0};
	config_fs_ctx_init(&ctx);
	EXPECT_EQ(fs_mkdir(&ctx.fs, STRV(SEP "checkout")), 0);
	EXPECT_EQ(write_ext(&ctx.fs, STRV(SEP "checkout" SEP "build.cfg"), STRV(".")), 0);

	char project[C_MAX_PATH];
	mem_set(project, 'p', sizeof(project));
	EXPECT_EQ(load_config(&ctx, STRVN(project, sizeof(project)), STRV(SEP "checkout"), STRV("checkout"), 0, ALLOC_STD), 1);
	EXPECT_EQ(ctx.registry.pkgs.cnt, 0);
	EXPECT_EQ(ctx.clone.calls, 0);

	config_fs_ctx_free(&ctx);
	END;
}

TEST(config_fs_empty)
{
	START;

	config_schema_t schema = {0};
	config_schema_init(&schema, 1, ALLOC_STD);

	registry_t registry = {0};
	registry_init(&registry, 1, ALLOC_STD);

	config_t config = {0};
	config_init(&config, 1, ALLOC_STD);

	config_t tmp = {0};
	config_init(&tmp, 1, ALLOC_STD);

	EXPECT_EQ(config_fs(NULL, NULL, NULL, NULL, NULL, NULL, STRV_NULL, STRV_NULL, STRV_NULL, 0, NULL, ALLOC_STD, DST_NONE()), 0);
	EXPECT_EQ(config_fs(&config, &tmp, &schema, &registry, NULL, NULL, STRV_NULL, STRV_NULL, STRV_NULL, 0, NULL, ALLOC_STD, DST_NONE()),
		  0);

	config_free(&config);
	config_free(&tmp);
	registry_free(&registry);
	config_schema_free(&schema);

	END;
}

TEST(config_fs_queue_init_failure)
{
	START;

	config_fs_ctx_t ctx = {0};
	config_fs_ctx_init(&ctx);
	test_alloc_slot_t slots[TEST_ALLOC_SLOTS(2048)];
	test_alloc_t pool;
	alloc_t alloc = test_alloc_init(&pool, slots, sizeof(slots) / sizeof(*slots))->alloc;
	pool.fail_at  = 1;
	EXPECT_EQ(load_config(&ctx, STRV_NULL, STRV_NULL, STRV("root"), 0, alloc), 1);
	EXPECT(test_alloc_clean(&pool));

	char dir[512];
	mem_set(dir, 'd', sizeof(dir));
	pool.max_size = sizeof(dir) - 1;
	EXPECT_EQ(load_config(&ctx, STRV_NULL, STRVN(dir, sizeof(dir)), STRV("root"), 0, alloc), 1);
	EXPECT(test_alloc_clean(&pool));
	config_fs_ctx_free(&ctx);

	END;
}

TEST(config_sync_plan_init_allocation_failure)
{
	START;

	test_alloc_slot_t slots[TEST_ALLOC_SLOTS(2048)];
	test_alloc_t pool;
	alloc_t alloc		= test_alloc_init(&pool, slots, sizeof(slots) / sizeof(*slots))->alloc;
	config_sync_plan_t plan = {0};

	EXPECT_PTR(config_sync_plan_init(&plan, 1, alloc), &plan);
	size_t calls = pool.calls;
	EXPECT(calls > 0);
	config_sync_plan_free(&plan);
	EXPECT(test_alloc_clean(&pool));

	for (size_t i = 1; i <= calls; i++) {
		pool.fail_at = pool.calls + i;
		EXPECT_NULL(config_sync_plan_init(&plan, 1, alloc));
		EXPECT_NULL(plan.items.data);
		EXPECT_NULL(plan.strs.buf.data);
		EXPECT_NULL(plan.strs.off.data);
		EXPECT(test_alloc_clean(&pool));

		pool.fail_at = 0;
		EXPECT_PTR(config_sync_plan_init(&plan, 1, alloc), &plan);
		config_sync_plan_free(&plan);
		EXPECT(test_alloc_clean(&pool));
	}

	END;
}

TEST(config_sync_plan_helpers)
{
	START;

	EXPECT_NULL(config_sync_plan_init(NULL, 1, ALLOC_STD));
	config_sync_plan_free(NULL);
	EXPECT_EQ(config_sync_plan_add_ext(NULL, STRV("uri"), STRV("name")), 1);

	config_sync_plan_t plan = {0};
	EXPECT_PTR(config_sync_plan_init(&plan, 1, ALLOC_STD), &plan);
	EXPECT_EQ(config_sync_plan_add_ext(&plan, STRV("uri"), STRV("name")), 0);
	EXPECT_EQ(config_sync_plan_add_dir(&plan, STRV("pkgs/p1"), STRV("p1")), 0);
	EXPECT_EQ(config_sync_plan_add_dir(&plan, STRV("pkgs/p1"), STRV("p1")), 0);
	EXPECT_EQ(plan.items.cnt, 2);
	config_sync_plan_free(&plan);

	config_sync_plan_t path_fail = {0};
	EXPECT_PTR(config_sync_plan_init(&path_fail, 1, ALLOC_STD), &path_fail);
	path_fail.strs.off.cnt = path_fail.strs.off.cap;
	mem_oom(1);
	EXPECT_EQ(config_sync_plan_add_dir(&path_fail, STRV("0123456789abcdef0"), STRV("p1")), 1);
	mem_oom(0);
	config_sync_plan_free(&path_fail);

	config_sync_plan_t uri_fail = {0};
	EXPECT_PTR(config_sync_plan_init(&uri_fail, 1, ALLOC_STD), &uri_fail);
	uri_fail.strs.off.cnt = uri_fail.strs.off.cap;
	mem_oom(1);
	EXPECT_EQ(config_sync_plan_add_ext(&uri_fail, STRV("0123456789abcdef0"), STRV("repo")), 1);
	mem_oom(0);
	config_sync_plan_free(&uri_fail);

	config_sync_plan_t name_fail = {0};
	EXPECT_PTR(config_sync_plan_init(&name_fail, 1, ALLOC_STD), &name_fail);
	name_fail.strs.off.cnt = name_fail.strs.off.cap - 1;
	mem_oom(1);
	EXPECT_EQ(config_sync_plan_add_ext(&name_fail, STRV("uri"), STRV("repo")), 1);
	mem_oom(0);
	config_sync_plan_free(&name_fail);

	config_sync_plan_t item_fail = {0};
	EXPECT_PTR(config_sync_plan_init(&item_fail, 2, ALLOC_STD), &item_fail);
	EXPECT_EQ(config_sync_plan_add_ext(&item_fail, STRV("u"), STRV("n")), 0);
	item_fail.items.cnt = item_fail.items.cap;
	mem_oom(1);
	EXPECT_EQ(config_sync_plan_add_ext(&item_fail, STRV("u2"), STRV("n2")), 1);
	mem_oom(0);
	config_sync_plan_free(&item_fail);
	config_sync_plan_free(&plan);

	END;
}

TEST(config_fs_pkgs_queue)
{
	START;

	config_schema_t schema = {0};
	config_schema_init(&schema, 16, ALLOC_STD);
	mod_base_init(0, &schema, ALLOC_STD);
	mods_init(&schema);

	registry_t registry = {0};
	registry_init(&registry, 1, ALLOC_STD);

	config_t config = {0};
	config_init(&config, 1, ALLOC_STD);

	config_t tmp = {0};
	config_init(&tmp, 1, ALLOC_STD);

	fs_t fs = {0};
	fs_init(&fs, 8, 1, ALLOC_STD);

	fs_mkdir(&fs, STRV("pkgs"));
	fs_mkdir(&fs, STRV("pkgs/p1"));
	fs_mkdir(&fs, STRV("pkgs/p1/src"));
	fs_mkdir(&fs, STRV("pkgs/p2"));
	fs_mkdir(&fs, STRV("pkgs/p2/src"));

	proc_t proc = {0};
	proc_init(&proc, 32, 1, ALLOC_STD);

	char storage[256] = {0};
	str_t buf	  = STRB(storage, 0);

	EXPECT_EQ(config_fs(&config, &tmp, &schema, &registry, &fs, &proc, STRV_NULL, STRV_NULL, STRV_NULL, 0, &buf, ALLOC_STD, DST_NONE()),
		  0);

	char out[512]	   = {0};
	char expected[512] = "pkgs += p1\n"
			     "p1:path ?= pkgs" SEP "p1\n"
			     "p1:tgts += p1\n"
			     "p1:p1:type = 2\n"
			     "p1:p1:src = src\n"
			     "p1:p1:inc = include\n"
			     "p1:p1:incs_priv = src\n"
			     "pkgs += p2\n"
			     "p2:path ?= pkgs" SEP "p2\n"
			     "p2:tgts += p2\n"
			     "p2:p2:type = 2\n"
			     "p2:p2:src = src\n"
			     "p2:p2:inc = include\n"
			     "p2:p2:incs_priv = src\n";
	config_print(&config, &schema, &registry, DST_BUF(out));
	EXPECT_STR(out, expected);

	proc_free(&proc);
	fs_free(&fs);
	config_free(&tmp);
	config_free(&config);
	registry_free(&registry);
	mods_free();
	config_schema_free(&schema);

	END;
}

TEST(config_fs_ext_sync_queue_oom)
{
	START;

	char repo[301] = {0};
	mem_set(repo, 'r', sizeof(repo) - 1);
	char cur_path[271] = {0};
	mem_set(cur_path, 'p', sizeof(cur_path) - 1);

	char cfg[640] = {0};
	str_t cfg_buf = STRB(cfg, 0);
	str_cat(&cfg_buf, STRV("ext:\n\"https://host/"));
	str_cat(&cfg_buf, STRV(repo));
	str_cat(&cfg_buf, STRV(".git\"\n\n"));

	config_schema_t schema = {0};
	config_schema_init(&schema, 16, ALLOC_STD);
	mod_base_init(0, &schema, ALLOC_STD);
	mods_init(&schema);

	registry_t registry = {0};
	registry_init(&registry, 1, ALLOC_STD);

	config_t config = {0};
	config_init(&config, 1, ALLOC_STD);

	config_t tmp = {0};
	config_init(&tmp, 1, ALLOC_STD);

	fs_t fs = {0};
	fs_init(&fs, 4, 1, ALLOC_STD);

	fs_mkdir(&fs, STRV(cur_path));
	void *f;
	path_t cfg_path = {0};
	path_init(&cfg_path, STRV(cur_path));
	path_push(&cfg_path, STRV("build.cfg"));
	fs_open(&fs, STRVS(cfg_path), "w", &f);
	fs_writes(&fs, f, STRVS(cfg_buf));
	fs_close(&fs, f);

	char storage[1024] = {0};
	str_t buf	   = STRB(storage, 0);

	fail_alloc_ctx_t ctx = {.fail_at = 2};
	alloc_t alloc	     = {.alloc = fail_realloc_alloc, .realloc = fail_realloc_realloc, .free = fail_realloc_free, .priv = &ctx};

	log_set_quiet(0, 1);
	int ret = config_fs(
		&config, &tmp, &schema, &registry, &fs, NULL, STRV_NULL, STRV(cur_path), STRV("proj"), 0, &buf, alloc, DST_NONE());
	log_set_quiet(0, 0);
	int gitignore = fs_isfile(&fs, STRV("tmp/.gitignore"));

	path_t path = {0};
	path_init(&path, STRV("tmp/ext"));
	path_push(&path, STRV(repo));
	int extdir = fs_isdir(&fs, STRVS(path));

	EXPECT_EQ(ret, 1);
	EXPECT_EQ(ctx.cnt, 2);
	EXPECT_EQ(gitignore, 0);
	EXPECT_EQ(extdir, 0);

	fs_free(&fs);
	config_free(&tmp);
	config_free(&config);
	registry_free(&registry);
	mods_free();
	config_schema_free(&schema);

	END;
}

TEST(config_fs_ext_tmp_conflicts)
{
	START;

	for (int block_tmp = 0; block_tmp <= 1; block_tmp++) {
		config_fs_ctx_t ctx = {0};
		config_fs_ctx_init(&ctx);
		char errors[256] = {0};
		ctx.errors	 = DST_BUF(errors);
		EXPECT_EQ(write_ext(&ctx.fs, STRV("build.cfg"), STRV("https://host/repo.git")), 0);
		if (block_tmp) {
			EXPECT_EQ(fs_mkfile(&ctx.fs, STRV("tmp")), 0);
		} else {
			EXPECT_EQ(fs_mkpath(&ctx.fs, STRV_NULL, STRV("tmp/.gitignore")), 0);
		}

		int quiet = log_set_quiet(0, 1);
		int ret	  = load_config(&ctx, STRV_NULL, STRV_NULL, STRV("proj"), CONFIG_FS_DEFAULT, ALLOC_STD);
		log_set_quiet(0, quiet);
		EXPECT_EQ(ret, 1);
		EXPECT_STR(errors, "Cannot prepare Git dependency directory 'tmp" SEP "ext" SEP "repo" SEP "'\n");
		EXPECT_EQ(ctx.clone.calls, 0);
		EXPECT_EQ(fs_isdir(&ctx.fs, STRV("tmp/ext")), 0);
		config_fs_ctx_free(&ctx);
	}

	END;
}

TEST(config_fs_ext_path_limits)
{
	START;

	char name[C_MAX_PATH];
	mem_set(name, 'x', sizeof(name));
	// The shorter destination fits, but leaves no room for the .git suffix.
	const size_t lengths[] = {sizeof(name), sizeof(name) - sizeof("tmp/ext/") - 2};
	for (size_t i = 0; i < sizeof(lengths) / sizeof(*lengths); i++) {
		config_fs_ctx_t ctx = {0};
		config_fs_ctx_init(&ctx);
		char errors[C_MAX_PATH + 64] = {0};
		char expected[sizeof(errors)];
		ctx.errors = DST_BUF(errors);
		int len	   = (int)lengths[i];
		str_t uri  = strf("https://host/%.*s.git", len, name);
		EXPECT_EQ(write_ext(&ctx.fs, STRV("build.cfg"), STRVS(uri)), 0);
		str_free(&uri);
		if (i == 0) {
			c_sprintf(expected, sizeof(expected), 0, "Invalid Git dependency path for '%.*s'\n", len, name);
		} else {
			c_sprintf(expected,
				  sizeof(expected),
				  0,
				  "Git dependency path is too long: 'tmp" SEP "ext" SEP "%.*s" SEP "'\n",
				  len,
				  name);
		}
		EXPECT_EQ(load_config(&ctx, STRV_NULL, STRV_NULL, STRV("proj"), CONFIG_FS_DEFAULT, ALLOC_STD), 1);
		EXPECT_STR(errors, expected);
		EXPECT_EQ(ctx.clone.calls, 0);
		EXPECT_EQ(fs_isdir(&ctx.fs, STRV("tmp")), 0);
		config_fs_ctx_free(&ctx);
	}

	END;
}

TEST(config_fs_ext_invalid_uri)
{
	START;

	// Modules can submit length-delimited URIs that the build.cfg parser rejects.
	strv_t uris[] = {STRV_NULL, STRV("https://host/one\0two/repo.git")};
	for (size_t i = 0; i < sizeof(uris) / sizeof(*uris); i++) {
		config_fs_ctx_t ctx = {0};
		config_fs_ctx_init(&ctx);
		char errors[256] = {0};
		ctx.errors	 = DST_BUF(errors);
		mod_t *mod	 = find_mod(STRV("mod_pkgs"));
		EXPECT_NOT_NULL(mod);
		mod_t saved	  = *mod;
		ext_fixture_t ext = {.uri = uris[i], .count = 1};
		mod->config_fs	  = ext_config_fs;
		mod->priv	  = &ext;
		int ret		  = load_config(&ctx, STRV_NULL, STRV_NULL, STRV("proj"), CONFIG_FS_DEFAULT, ALLOC_STD);
		*mod		  = saved;

		EXPECT_EQ(ret, 1);
		EXPECT_STR(errors, "Invalid Git repository for 'tmp" SEP "ext" SEP "r" SEP "'\n");
		EXPECT_EQ(ctx.clone.calls, 0);
		config_fs_ctx_free(&ctx);
	}

	END;
}

TEST(config_fs_ext_clone_uri_oom)
{
	START;

	// A failed launch ends the sync immediately after the URL allocation.
	size_t calls = 0;
	for (int fail = 0; fail <= 1; fail++) {
		mem_stats_t stats = {0};
		mem_stats_scope_t scope;
		mem_stats_scope_enter(&scope, &stats);
		config_fs_ctx_t ctx = {0};
		config_fs_ctx_init(&ctx);
		char errors[256] = {0};
		ctx.errors	 = DST_BUF(errors);
		ctx.clone.error	 = CERR_NOT_FOUND;
		EXPECT_EQ(write_ext(&ctx.fs, STRV("build.cfg"), STRV("https://host/repo.git")), 0);
		size_t start = stats.allocs + stats.reallocs;
		int quiet    = log_set_quiet(0, 1);
		mem_oom_at(calls);
		int ret = load_config(&ctx, STRV_NULL, STRV_NULL, STRV("proj"), CONFIG_FS_DEFAULT, ALLOC_STD);
		mem_oom_at(0);
		log_set_quiet(0, quiet);
		EXPECT_EQ(ret, 1);
		if (fail) {
			EXPECT_EQ(ctx.clone.calls, 0);
			EXPECT_STR(errors, "Cannot allocate Git repository URL for 'tmp" SEP "ext" SEP "repo" SEP "'\n");
		} else {
			EXPECT_EQ(ctx.clone.calls, 1);
			calls = stats.allocs + stats.reallocs - start;
		}
		config_fs_ctx_free(&ctx);
		mem_stats_scope_leave(&scope);
		EXPECT_EQ(stats.mem, 0);
	}

	END;
}

TEST(config_fs_ext_clone_argv)
{
	START;

	config_fs_ctx_t ctx = {0};
	config_fs_ctx_init(&ctx);
	const char *argv[] = {"git", "clone", "--", "https://host/a & b/repo.git", "my app" SEP "tmp" SEP "ext" SEP "repo" SEP, NULL};
	ctx.clone.expected = argv;
	EXPECT_EQ(fs_mkdir(&ctx.fs, STRV("my app")), 0);
	EXPECT_EQ(write_ext(&ctx.fs, STRV("my app/build.cfg"), STRV("https://host/a & b/repo.git")), 0);
	EXPECT_EQ(load_config(&ctx, STRV("my app"), STRV_NULL, STRV("proj"), CONFIG_FS_DEFAULT, ALLOC_STD), 0);
	EXPECT_EQ(ctx.clone.calls, 1);
	EXPECT_EQ(fs_isfile(&ctx.fs, STRV("my app/tmp/.gitignore")), 1);
	EXPECT_EQ(fs_isdir(&ctx.fs, STRV("my app/tmp/ext/repo")), 1);
	config_fs_ctx_free(&ctx);

	END;
}

TEST(config_fs_ext_develop_argv)
{
	START;

	const struct {
		const char *uri;
		const char *remote;
		const char *path;
	} cases[] = {
		{"https://host/user/repo.git", "git@host:user/repo.git", "tmp" SEP "ext" SEP "repo" SEP},
		{"https://host/user/repo.zip", "https://host/user/repo.zip", "tmp" SEP "ext" SEP "repo" SEP},
		{"https://git.example.com.git", "https://git.example.com.git", "tmp" SEP "ext" SEP "git" SEP},
		{"git@host:user/repo.git", "git@host:user/repo.git", "tmp" SEP "ext" SEP "repo" SEP},
	};

	for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
		config_fs_ctx_t ctx = {0};
		config_fs_ctx_init(&ctx);
		const char *argv[] = {"git", "clone", "--", cases[i].remote, cases[i].path, NULL};
		ctx.clone.expected = argv;
		EXPECT_EQ(write_ext(&ctx.fs, STRV("build.cfg"), strv_cstr(cases[i].uri)), 0);
		EXPECT_EQ(load_config(&ctx, STRV_NULL, STRV_NULL, STRV("proj"), CONFIG_FS_DEVELOP, ALLOC_STD), 0);
		EXPECT_EQ(ctx.clone.calls, 1);
		config_fs_ctx_free(&ctx);
	}

	END;
}

TEST(config_fs_ext_clone_failure)
{
	START;

	const struct {
		cerr_t error;
		int code;
		const char *message;
	} cases[] = {
		{CERR_NOT_FOUND, -1, "Cannot run git clone for 'tmp" SEP "ext" SEP "repo" SEP "': Not found\n"},
		{CERR_OK, 128, "fatal: clone failed\ngit clone for 'tmp" SEP "ext" SEP "repo" SEP "' exited with code 128\n"},
	};

	for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
		config_fs_ctx_t ctx = {0};
		config_fs_ctx_init(&ctx);
		char errors[256] = {0};
		ctx.errors	 = DST_BUF(errors);
		ctx.clone.error	 = cases[i].error;
		ctx.clone.code	 = cases[i].code;
		if (!ctx.clone.error) {
			ctx.clone.output = tmpfile();
			EXPECT_NOT_NULL(ctx.clone.output);
			if (ctx.clone.output) {
				fputs("fatal: clone failed\n", ctx.clone.output);
				rewind(ctx.clone.output);
			}
		}
		EXPECT_EQ(write_ext(&ctx.fs, STRV("build.cfg"), STRV("https://host/repo.git")), 0);
		EXPECT_EQ(fs_mkpath(&ctx.fs, STRV_NULL, STRV("tmp/ext/repo/src")), 0);
		EXPECT_EQ(load_config(&ctx, STRV_NULL, STRV_NULL, STRV("proj"), CONFIG_FS_DEFAULT, ALLOC_STD), 1);
		EXPECT_EQ(ctx.clone.calls, 1);
		EXPECT_EQ(ctx.registry.pkgs.cnt, 0);
		EXPECT_STR(errors, cases[i].message);
		if (ctx.clone.output) {
			fclose(ctx.clone.output);
		}
		config_fs_ctx_free(&ctx);
	}

	END;
}

TEST(config_fs_ext_cached)
{
	START;

	for (int worktree = 0; worktree <= 1; worktree++) {
		config_fs_ctx_t ctx = {0};
		config_fs_ctx_init(&ctx);
		EXPECT_EQ(write_ext(&ctx.fs, STRV("build.cfg"), STRV("https://host/repo.git")), 0);
		EXPECT_EQ(fs_mkpath(&ctx.fs, STRV_NULL, STRV("tmp/ext/repo/src")), 0);
		strv_t git = STRV("tmp/ext/repo/.git");
		EXPECT_EQ(worktree ? fs_mkfile(&ctx.fs, git) : fs_mkdir(&ctx.fs, git), 0);
		EXPECT_EQ(load_config(&ctx, STRV_NULL, STRV_NULL, STRV("proj"), CONFIG_FS_DEFAULT, ALLOC_STD), 0);
		EXPECT_EQ(ctx.clone.calls, 0);
		EXPECT_EQ(ctx.registry.pkgs.cnt, 1);
		config_fs_ctx_free(&ctx);
	}

	END;
}

TEST(config_fs_ext_sync_name_ref)
{
	START;

	strv_t name = STRV("really_long_repo_name_that_forces_strbuf_reallocation");

	config_schema_t schema = {0};
	config_schema_init(&schema, 16, ALLOC_STD);
	mod_base_init(0, &schema, ALLOC_STD);
	mods_init(&schema);

	registry_t registry = {0};
	registry_init(&registry, 1, ALLOC_STD);

	config_t config = {0};
	config_init(&config, 1, ALLOC_STD);

	config_t tmp = {0};
	config_init(&tmp, 1, ALLOC_STD);

	fs_t fs = {0};
	fs_init(&fs, 8, 1, ALLOC_STD);

	void *f;
	fs_open(&fs, STRV("build.cfg"), "w", &f);
	fs_writes(&fs, f, STRV("ext:\n\"https://host/really_long_repo_name_that_forces_strbuf_reallocation.git\"\n\n"));
	fs_close(&fs, f);

	path_t path = {0};
	path_init(&path, STRV("tmp"));
	path_push(&path, STRV("ext"));
	path_push(&path, name);
	path_push(&path, STRV("src"));
	fs_mkpath(&fs, STRV_NULL, STRVS(path));

	char storage[256] = {0};
	str_t buf	  = STRB(storage, 0);

	EXPECT_EQ(
		config_fs(&config, &tmp, &schema, &registry, &fs, NULL, STRV_NULL, STRV_NULL, STRV("proj"), 0, &buf, ALLOC_STD, DST_NONE()),
		0);

	char out[2048] = {0};
	config_print(&config, &schema, &registry, DST_BUF(out));
	EXPECT_STR(out,
		   "pkgs += really_long_repo_name_that_forces_strbuf_reallocation\n"
		   "really_long_repo_name_that_forces_strbuf_reallocation:path ?= tmp" SEP "ext" SEP
		   "really_long_repo_name_that_forces_strbuf_reallocation" SEP "\n"
		   "really_long_repo_name_that_forces_strbuf_reallocation:tgts += really_long_repo_name_that_forces_strbuf_reallocation\n"
		   "really_long_repo_name_that_forces_strbuf_reallocation:really_long_repo_name_that_forces_strbuf_reallocation:type = 2\n"
		   "really_long_repo_name_that_forces_strbuf_reallocation:really_long_repo_name_that_forces_strbuf_reallocation:src = src\n"
		   "really_long_repo_name_that_forces_strbuf_reallocation:really_long_repo_name_that_forces_strbuf_reallocation:inc = "
		   "include\n"
		   "really_long_repo_name_that_forces_strbuf_reallocation:really_long_repo_name_that_forces_strbuf_reallocation:incs_priv "
		   "= src\n");

	fs_free(&fs);
	config_free(&tmp);
	config_free(&config);
	registry_free(&registry);
	mods_free();
	config_schema_free(&schema);

	END;
}

TEST(config_fs_ext_sync_dir_ref_duplicate)
{
	START;

	config_schema_t schema = {0};
	config_schema_init(&schema, 16, ALLOC_STD);
	mod_base_init(0, &schema, ALLOC_STD);
	mods_init(&schema);

	registry_t registry = {0};
	registry_init(&registry, 1, ALLOC_STD);

	config_t config = {0};
	config_init(&config, 1, ALLOC_STD);

	config_t tmp = {0};
	config_init(&tmp, 1, ALLOC_STD);

	fs_t fs = {0};
	fs_init(&fs, 4, 1, ALLOC_STD);

	mod_t *mod = find_mod(STRV("mod_pkgs"));
	EXPECT_NOT_NULL(mod);
	mod_t saved	  = *mod;
	ext_fixture_t ext = {.uri = STRV("u"), .count = 2};
	mod->config_fs	  = ext_config_fs;
	mod->priv	  = &ext;

	char storage[256] = {0};
	str_t buf	  = STRB(storage, 0);

	EXPECT_EQ(
		config_fs(&config, &tmp, &schema, &registry, &fs, NULL, STRV_NULL, STRV_NULL, STRV("proj"), 0, &buf, ALLOC_STD, DST_NONE()),
		0);

	*mod = saved;
	fs_free(&fs);
	config_free(&tmp);
	config_free(&config);
	registry_free(&registry);
	mods_free();
	config_schema_free(&schema);

	END;
}

TEST(config_fs_ext_sync_dir_ref_str_oom)
{
	START;

	config_schema_t schema = {0};
	config_schema_init(&schema, 16, ALLOC_STD);
	mod_base_init(0, &schema, ALLOC_STD);
	mods_init(&schema);

	registry_t registry = {0};
	registry_init(&registry, 1, ALLOC_STD);

	config_t config = {0};
	config_init(&config, 1, ALLOC_STD);

	config_t tmp = {0};
	config_init(&tmp, 1, ALLOC_STD);

	fs_t fs = {0};
	fs_init(&fs, 4, 1, ALLOC_STD);

	mod_t *mod = find_mod(STRV("mod_pkgs"));
	EXPECT_NOT_NULL(mod);
	int (*config_fs_fn)(mod_t *,
			    config_t *,
			    config_t *,
			    const config_schema_t *,
			    registry_t *,
			    config_sync_plan_t *,
			    fs_t *,
			    strv_t,
			    strv_t,
			    strv_t,
			    str_t *,
			    alloc_t,
			    dst_t) = mod->config_fs;
	mod->config_fs		   = ext_str_full_config_fs;

	char storage[256] = {0};
	str_t buf	  = STRB(storage, 0);

	fail_alloc_ctx_t ctx = {.fail_at = 1};
	alloc_t alloc	     = {.alloc = fail_realloc_alloc, .realloc = fail_realloc_realloc, .free = fail_realloc_free, .priv = &ctx};

	log_set_quiet(0, 1);
	EXPECT_EQ(config_fs(&config, &tmp, &schema, &registry, &fs, NULL, STRV_NULL, STRV_NULL, STRV_NULL, 0, &buf, alloc, DST_NONE()), 1);
	log_set_quiet(0, 0);

	mod->config_fs = config_fs_fn;
	fs_free(&fs);
	config_free(&tmp);
	config_free(&config);
	registry_free(&registry);
	mods_free();
	config_schema_free(&schema);

	END;
}

TEST(config_fs_ext_sync_dir_ref_item_oom)
{
	START;

	config_schema_t schema = {0};
	config_schema_init(&schema, 16, ALLOC_STD);
	mod_base_init(0, &schema, ALLOC_STD);
	mods_init(&schema);

	registry_t registry = {0};
	registry_init(&registry, 1, ALLOC_STD);

	config_t config = {0};
	config_init(&config, 1, ALLOC_STD);

	config_t tmp = {0};
	config_init(&tmp, 1, ALLOC_STD);

	fs_t fs = {0};
	fs_init(&fs, 4, 1, ALLOC_STD);

	mod_t *mod = find_mod(STRV("mod_pkgs"));
	EXPECT_NOT_NULL(mod);
	mod_t saved	  = *mod;
	ext_fixture_t ext = {.uri = STRV("u"), .count = 3};
	mod->config_fs	  = ext_config_fs;
	mod->priv	  = &ext;

	char storage[256] = {0};
	str_t buf	  = STRB(storage, 0);

	fail_alloc_ctx_t ctx = {.fail_at = 1};
	alloc_t alloc	     = {.alloc = fail_realloc_alloc, .realloc = fail_realloc_realloc, .free = fail_realloc_free, .priv = &ctx};

	log_set_quiet(0, 1);
	EXPECT_EQ(config_fs(&config, &tmp, &schema, &registry, &fs, NULL, STRV_NULL, STRV_NULL, STRV_NULL, 0, &buf, alloc, DST_NONE()), 1);
	log_set_quiet(0, 0);

	*mod = saved;
	fs_free(&fs);
	config_free(&tmp);
	config_free(&config);
	registry_free(&registry);
	mods_free();
	config_schema_free(&schema);

	END;
}

TEST(config_fs_ext_sync_invalid)
{
	START;

	config_fs_ctx_t ctx = {0};
	config_fs_ctx_init(&ctx);
	EXPECT_EQ(write_ext(&ctx.fs, STRV("build.cfg"), STRV("https://host/repo.git")), 0);
	EXPECT_EQ(fs_mkpath(&ctx.fs, STRV_NULL, STRV("tmp/ext/repo")), 0);
	void *f;
	EXPECT_EQ(fs_open(&ctx.fs, STRV("tmp/ext/repo/build.cfg"), "w", &f), 0);
	EXPECT_EQ(fs_writes(&ctx.fs, f, STRV("ext:\nuri = invalid\n")), 0);
	EXPECT_EQ(fs_close(&ctx.fs, f), 0);

	log_set_quiet(0, 1);
	EXPECT_EQ(load_config(&ctx, STRV_NULL, STRV_NULL, STRV("proj"), CONFIG_FS_DEFAULT, ALLOC_STD), 1);
	log_set_quiet(0, 0);
	EXPECT_EQ(ctx.clone.calls, 1);
	config_fs_ctx_free(&ctx);

	END;
}

TEST(config_fs_invalid_work_kind)
{
	START;

	config_schema_t schema = {0};
	config_schema_init(&schema, 16, ALLOC_STD);
	mod_base_init(0, &schema, ALLOC_STD);
	mods_init(&schema);

	registry_t registry = {0};
	registry_init(&registry, 1, ALLOC_STD);

	config_t config = {0};
	config_init(&config, 1, ALLOC_STD);

	config_t tmp = {0};
	config_init(&tmp, 1, ALLOC_STD);

	fs_t fs = {0};
	fs_init(&fs, 1, 1, ALLOC_STD);

	mod_t *mod = find_mod(STRV("mod_pkgs"));
	EXPECT_NOT_NULL(mod);
	int (*config_fs_fn)(mod_t *,
			    config_t *,
			    config_t *,
			    const config_schema_t *,
			    registry_t *,
			    config_sync_plan_t *,
			    fs_t *,
			    strv_t,
			    strv_t,
			    strv_t,
			    str_t *,
			    alloc_t,
			    dst_t) = mod->config_fs;
	mod->config_fs		   = invalid_kind_config_fs;

	char storage[64] = {0};
	str_t buf	 = STRB(storage, 0);

	EXPECT_EQ(
		config_fs(&config, &tmp, &schema, &registry, &fs, NULL, STRV_NULL, STRV_NULL, STRV("proj"), 0, &buf, ALLOC_STD, DST_NONE()),
		1);

	mod->config_fs = config_fs_fn;
	fs_free(&fs);
	config_free(&tmp);
	config_free(&config);
	registry_free(&registry);
	mods_free();
	config_schema_free(&schema);

	END;
}

STEST(config_fs)
{
	SSTART;

	RUN(config_fs_empty);
	RUN(config_fs_queue_init_failure);
	RUN(config_sync_plan_init_allocation_failure);
	RUN(config_sync_plan_helpers);
	RUN(config_fs_pkgs_queue);
	RUN(config_fs_offline_cached);
	RUN(config_fs_offline_missing);
	RUN(config_fs_offline_init_failure);
	RUN(config_fs_local_nested);
	RUN(config_fs_local_absolute);
	RUN(config_fs_local_missing);
	RUN(config_fs_local_path_too_long);
	RUN(config_fs_dir_snapshot_oom);
	RUN(config_fs_local_project_path_limit);
	RUN(config_fs_ext_sync_queue_oom);
	RUN(config_fs_ext_tmp_conflicts);
	RUN(config_fs_ext_path_limits);
	RUN(config_fs_ext_invalid_uri);
	RUN(config_fs_ext_clone_uri_oom);
	RUN(config_fs_ext_clone_argv);
	RUN(config_fs_ext_develop_argv);
	RUN(config_fs_ext_clone_failure);
	RUN(config_fs_ext_cached);
	RUN(config_fs_ext_sync_name_ref);
	RUN(config_fs_ext_sync_dir_ref_duplicate);
	RUN(config_fs_ext_sync_dir_ref_str_oom);
	RUN(config_fs_ext_sync_dir_ref_item_oom);
	RUN(config_fs_ext_sync_invalid);
	RUN(config_fs_invalid_work_kind);

	SEND;
}
