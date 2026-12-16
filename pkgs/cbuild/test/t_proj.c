#include "proj.h"

#include "log.h"
#include "mem.h"
#include "test.h"
#include "test_alloc.h"

TEST(proj_init_allocation_failure)
{
	START;

	test_alloc_slot_t slots[TEST_ALLOC_SLOTS(2048)];
	test_alloc_t pool;
	alloc_t alloc = test_alloc_init(&pool, slots, sizeof(slots) / sizeof(*slots))->alloc;
	proj_t proj   = {0};

	EXPECT_PTR(proj_init(&proj, 1, 1, alloc), &proj);
	size_t calls = pool.calls;
	EXPECT(calls > 0);
	proj_free(&proj);
	EXPECT(test_alloc_clean(&pool));

	for (size_t i = 1; i <= calls; i++) {
		pool.fail_at = pool.calls + i;
		EXPECT_NULL(proj_init(&proj, 1, 1, alloc));
		EXPECT_NULL(proj.strs.buf.data);
		EXPECT_NULL(proj.strs.off.data);
		EXPECT_NULL(proj.pkgs.data);
		EXPECT_NULL(proj.targets.data);
		EXPECT_NULL(proj.deps.data);
		EXPECT_NULL(proj.lists.data);
		EXPECT(test_alloc_clean(&pool));

		pool.fail_at = 0;
		EXPECT_PTR(proj_init(&proj, 1, 1, alloc), &proj);
		proj_free(&proj);
		EXPECT(test_alloc_clean(&pool));
	}

	END;
}

TEST(proj_init_free)
{
	START;

	proj_t proj = {0};

	log_set_quiet(0, 1);
	EXPECT_NULL(proj_init(NULL, 0, 0, ALLOC_STD));
	log_set_quiet(0, 0);
	mem_oom(1);
	EXPECT_NULL(proj_init(&proj, 1, 0, ALLOC_STD));
	mem_oom(0);
	log_set_quiet(0, 1);
	EXPECT_PTR(proj_init(&proj, 1, 0, ALLOC_STD), &proj);
	log_set_quiet(0, 0);

	proj_free(&proj);
	proj_free(NULL);

	END;
}

TEST(proj_add_pkg)
{
	START;

	proj_t proj = {0};
	log_set_quiet(0, 1);
	proj_init(&proj, 0, 0, ALLOC_STD);
	log_set_quiet(0, 0);

	EXPECT_NULL(proj_add_pkg(NULL, NULL));
	mem_oom(1);
	EXPECT_NULL(proj_add_pkg(&proj, NULL));
	mem_oom(0);
	EXPECT_NOT_NULL(proj_add_pkg(&proj, NULL));

	proj_free(&proj);

	END;
}

TEST(proj_add_pkg_oom_strs)
{
	START;

	proj_t proj = {0};
	log_set_quiet(0, 1);
	proj_init(&proj, 1, 0, ALLOC_STD);
	log_set_quiet(0, 0);

	proj.strs.off.cnt = proj.strs.off.cap;
	mem_oom(1);
	EXPECT_NULL(proj_add_pkg(&proj, NULL));
	mem_oom(0);

	proj_free(&proj);

	END;
}

TEST(proj_get_pkg)
{
	START;

	proj_t proj = {0};
	log_set_quiet(0, 1);
	proj_init(&proj, 1, 0, ALLOC_STD);
	log_set_quiet(0, 0);

	uint id;
	pkg_t *pkg = proj_add_pkg(&proj, &id);

	EXPECT_NULL(proj_get_pkg(NULL, id));
	log_set_quiet(0, 1);
	EXPECT_NULL(proj_get_pkg(&proj, proj.pkgs.cnt));
	log_set_quiet(0, 0);
	EXPECT_PTR(proj_get_pkg(&proj, id), pkg);

	proj_free(&proj);

	END;
}

TEST(proj_find_pkg)
{
	START;

	proj_t proj = {0};
	log_set_quiet(0, 1);
	proj_init(&proj, 1, 0, ALLOC_STD);
	log_set_quiet(0, 0);

	uint pkg, found;
	pkg_t *data = proj_add_pkg(&proj, &pkg);

	EXPECT_NULL(proj_find_pkg(NULL, STRV_NULL, NULL));
	EXPECT_NULL(proj_find_pkg(&proj, STRV_NULL, NULL));
	EXPECT_NULL(proj_find_pkg(&proj, STRV("asd"), NULL));
	EXPECT_PTR(proj_find_pkg(&proj, STRV(""), &found), data);
	EXPECT_EQ(found, pkg);

	proj_free(&proj);

	END;
}

TEST(proj_add_target)
{
	START;

	proj_t proj = {0};
	log_set_quiet(0, 1);
	proj_init(&proj, 0, 0, ALLOC_STD);
	log_set_quiet(0, 0);

	uint pkg;
	proj_add_pkg(&proj, &pkg);

	EXPECT_NULL(proj_add_target(NULL, proj.pkgs.cnt, NULL));
	log_set_quiet(0, 1);
	EXPECT_NULL(proj_add_target(&proj, proj.pkgs.cnt, NULL));
	log_set_quiet(0, 0);
	mem_oom(1);
	EXPECT_NULL(proj_add_target(&proj, pkg, NULL));
	mem_oom(0);
	EXPECT_NOT_NULL(proj_add_target(&proj, pkg, NULL));

	proj_free(&proj);

	END;
}

TEST(proj_add_target_oom_strs)
{
	START;

	proj_t proj = {0};
	proj_init(&proj, 1, 1, ALLOC_STD);

	uint pkg;
	proj_add_pkg(&proj, &pkg);

	proj.strs.off.cnt = proj.strs.off.cap;
	mem_oom(1);
	EXPECT_NULL(proj_add_target(&proj, pkg, NULL));
	mem_oom(0);

	proj_free(&proj);

	END;
}

TEST(proj_get_target)
{
	START;

	proj_t proj = {0};
	proj_init(&proj, 1, 1, ALLOC_STD);

	uint pkg;
	proj_add_pkg(&proj, &pkg);

	uint id;
	target_t *target = proj_add_target(&proj, pkg, &id);

	EXPECT_NULL(proj_get_target(NULL, id));
	log_set_quiet(0, 1);
	EXPECT_NULL(proj_get_target(&proj, proj.targets.cnt));
	log_set_quiet(0, 0);
	EXPECT_PTR(proj_get_target(&proj, id), target);

	proj_free(&proj);

	END;
}

TEST(proj_find_target)
{
	START;

	proj_t proj = {0};
	proj_init(&proj, 2, 2, ALLOC_STD);

	uint pkg1, pkg2;
	proj_add_pkg(&proj, &pkg1);
	proj_add_pkg(&proj, &pkg2);

	EXPECT_NULL(proj_find_target(NULL, proj.pkgs.cnt, STRV_NULL, NULL));
	log_set_quiet(0, 1);
	EXPECT_NULL(proj_find_target(&proj, proj.pkgs.cnt, STRV_NULL, NULL));
	log_set_quiet(0, 0);
	EXPECT_NULL(proj_find_target(&proj, pkg2, STRV_NULL, NULL));

	proj_add_target(&proj, pkg1, NULL);

	uint target, found;
	target_t *data = proj_add_target(&proj, pkg2, &target);

	EXPECT_NULL(proj_find_target(&proj, pkg2, STRV_NULL, NULL));
	EXPECT_NULL(proj_find_target(&proj, pkg2, STRV("asd"), NULL));
	EXPECT_PTR(proj_find_target(&proj, pkg2, STRV(""), &found), data);
	EXPECT_EQ(found, target);

	proj_free(&proj);

	END;
}

TEST(proj_set_str)
{
	START;

	proj_t proj = {0};
	proj_init(&proj, 2, 2, ALLOC_STD);

	pkg_t *pkg = proj_add_pkg(&proj, NULL);

	EXPECT_EQ(proj_set_str(NULL, proj.strs.off.cnt, STRV_NULL), 1);
	log_set_quiet(0, 1);
	EXPECT_EQ(proj_set_str(&proj, proj.strs.off.cnt, STRV_NULL), 1);
	log_set_quiet(0, 0);
	EXPECT_EQ(proj_set_str(&proj, pkg->strs + PKG_STR_NAME, STRV_NULL), 0);

	proj_free(&proj);

	END;
}

TEST(proj_get_str)
{
	START;

	proj_t proj = {0};
	proj_init(&proj, 2, 2, ALLOC_STD);

	pkg_t *pkg = proj_add_pkg(&proj, NULL);

	EXPECT_NULL(proj_get_str(NULL, proj.strs.off.cnt).data);
	log_set_quiet(0, 1);
	EXPECT_NULL(proj_get_str(&proj, proj.strs.off.cnt).data);
	log_set_quiet(0, 0);
	strv_t name = proj_get_str(&proj, pkg->strs + PKG_STR_NAME);
	EXPECT_STRN(name.data, "", name.len);

	proj_free(&proj);

	END;
}

TEST(proj_add_dep)
{
	START;

	proj_t proj = {0};
	proj_init(&proj, 2, 2, ALLOC_STD);

	uint pkg1, pkg2;
	proj_add_pkg(&proj, &pkg1);
	proj_add_pkg(&proj, &pkg2);

	uint target1, target2;
	proj_add_target(&proj, pkg1, &target1);
	proj_add_target(&proj, pkg2, &target2);

	EXPECT_EQ(proj_add_dep(NULL, proj.targets.cnt, proj.targets.cnt), 1);
	log_set_quiet(0, 1);
	EXPECT_EQ(proj_add_dep(&proj, proj.targets.cnt, proj.targets.cnt), 1);
	log_set_quiet(0, 0);
	proj.deps.cnt = proj.deps.cap;
	mem_oom(1);
	EXPECT_EQ(proj_add_dep(&proj, target1, target2), 1);
	mem_oom(0);
	EXPECT_EQ(proj_add_dep(&proj, target1, target2), 0);

	proj_free(&proj);

	END;
}

TEST(proj_add_inc_priv)
{
	START;

	proj_t proj = {0};
	proj_init(&proj, 2, 2, ALLOC_STD);

	uint pkg;
	proj_add_pkg(&proj, &pkg);

	uint target;
	proj_add_target(&proj, pkg, &target);

	EXPECT_EQ(proj_add_inc_priv(NULL, proj.targets.cnt, STRV_NULL), 1);
	log_set_quiet(0, 1);
	EXPECT_EQ(proj_add_inc_priv(&proj, proj.targets.cnt, STRV_NULL), 1);
	log_set_quiet(0, 0);

	mem_oom(1);
	uint strs_cnt	  = proj.strs.off.cnt;
	proj.strs.off.cnt = proj.strs.off.cap;
	EXPECT_EQ(proj_add_inc_priv(&proj, target, STRV_NULL), 1);
	proj.strs.off.cnt = strs_cnt;

	uint lists_cnt = proj.lists.cnt;
	proj.lists.cnt = proj.lists.cap;
	EXPECT_EQ(proj_add_inc_priv(&proj, target, STRV_NULL), 1);
	proj.lists.cnt = lists_cnt;
	mem_oom(0);

	EXPECT_EQ(proj_add_inc_priv(&proj, target, STRV_NULL), 0);

	proj_free(&proj);

	END;
}

TEST(proj_print)
{
	START;

	proj_t proj = {0};
	proj_init(&proj, 2, 2, ALLOC_STD);

	uint p1, p2;
	uint t1, t2;

	proj_add_pkg(&proj, &p1);
	proj_add_pkg(&proj, &p2);

	proj_add_target(&proj, p1, &t1);
	proj_add_target(&proj, p2, &t2);

	proj_add_dep(&proj, t1, t2);
	proj_add_inc_priv(&proj, t1, STRV("inc1"));
	proj_add_inc_priv(&proj, t1, STRV("inc2"));

	char buf[512] = {0};
	EXPECT_EQ(proj_print(NULL, DST_BUF(buf)), 0);
	EXPECT_EQ(proj_print(&proj, DST_BUF(buf)), 393);
	EXPECT_STR(buf,
		   "[project]\n"
		   "NAME: \n"
		   "OUTDIR: \n"
		   "\n"
		   "[pkg]\n"
		   "NAME: \n"
		   "PATH: \n"
		   "URI: \n"
		   "URI_FILE: \n"
		   "URI_NAME: \n"
		   "URI_VER: \n"
		   "URI_DIR: \n"
		   "\n"
		   "[target]\n"
		   "NAME: \n"
		   "TYPE: UNKNOWN\n"
		   "SRC: \n"
		   "INC: \n"
		   "PREP: \n"
		   "CONF: \n"
		   "COMP: \n"
		   "INST: \n"
		   "OUT: \n"
		   "TGT: \n"
		   "TYPE: 0\n"
		   "INCS PRIV: inc1, inc2\n"
		   "DEPS: :\n"
		   "\n"
		   "[pkg]\n"
		   "NAME: \n"
		   "PATH: \n"
		   "URI: \n"
		   "URI_FILE: \n"
		   "URI_NAME: \n"
		   "URI_VER: \n"
		   "URI_DIR: \n"
		   "\n"
		   "[target]\n"
		   "NAME: \n"
		   "TYPE: UNKNOWN\n"
		   "SRC: \n"
		   "INC: \n"
		   "PREP: \n"
		   "CONF: \n"
		   "COMP: \n"
		   "INST: \n"
		   "OUT: \n"
		   "TGT: \n"
		   "TYPE: 0\n"
		   "INCS PRIV:\n"
		   "DEPS:\n")

	proj_free(&proj);

	END;
}

STEST(proj)
{
	SSTART;

	RUN(proj_init_allocation_failure);
	RUN(proj_init_free);
	RUN(proj_add_pkg);
	RUN(proj_add_pkg_oom_strs);
	RUN(proj_get_pkg);
	RUN(proj_find_pkg);
	RUN(proj_add_target);
	RUN(proj_add_target_oom_strs);
	RUN(proj_get_target);
	RUN(proj_find_target);
	RUN(proj_set_str);
	RUN(proj_get_str);
	RUN(proj_add_dep);
	RUN(proj_add_inc_priv);
	RUN(proj_print);

	SEND;
}
