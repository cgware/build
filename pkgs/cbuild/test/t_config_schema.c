#include "config_schema.h"

#include "log.h"
#include "mem.h"
#include "test.h"
#include "test_alloc.h"

TEST(config_schema_init_allocation_failure)
{
	START;

	test_alloc_slot_t slots[TEST_ALLOC_SLOTS(2048)];
	test_alloc_t pool;
	alloc_t alloc          = test_alloc_init(&pool, slots, sizeof(slots) / sizeof(*slots))->alloc;
	config_schema_t schema = {0};

	EXPECT_PTR(config_schema_init(&schema, 1, alloc), &schema);
	size_t calls = pool.calls;
	EXPECT(calls > 0);
	config_schema_free(&schema);
	EXPECT(test_alloc_clean(&pool));

	for (size_t i = 1; i <= calls; i++) {
		pool.fail_at = pool.calls + i;
		EXPECT_NULL(config_schema_init(&schema, 1, alloc));
		EXPECT_NULL(schema.ops.data);
		EXPECT_NULL(schema.strs.data);
		EXPECT(test_alloc_clean(&pool));

		pool.fail_at = 0;
		EXPECT_PTR(config_schema_init(&schema, 1, alloc), &schema);
		config_schema_free(&schema);
		EXPECT(test_alloc_clean(&pool));
	}

	END;
}

TEST(config_schema_init_free)
{
	START;

	config_schema_t schema = {0};

	log_set_quiet(0, 1);
	EXPECT_NULL(config_schema_init(NULL, 0, ALLOC_STD));
	log_set_quiet(0, 0);
	mem_oom(1);
	EXPECT_NULL(config_schema_init(&schema, 1, ALLOC_STD));
	mem_oom(0);
	EXPECT_PTR(config_schema_init(&schema, 1, ALLOC_STD), &schema);

	config_schema_free(&schema);
	config_schema_free(NULL);

	END;
}

TEST(config_schema_add_ops)
{
	START;

	config_schema_t schema = {0};
	config_schema_init(&schema, 1, ALLOC_STD);

	config_schema_op_desc_t desc = {0};

	EXPECT_EQ(config_schema_add_ops(NULL, NULL, 0), 1);
	EXPECT_EQ(config_schema_add_ops(&schema, NULL, 0), 0);
	mem_oom(1);
	schema.strs.used = schema.strs.size;
	EXPECT_EQ(config_schema_add_ops(&schema, &desc, sizeof(desc)), 1);
	schema.strs.used = 0;
	schema.ops.cnt	 = schema.ops.cap;
	EXPECT_EQ(config_schema_add_ops(&schema, &desc, sizeof(desc)), 1);
	schema.ops.cnt = 0;
	mem_oom(0);
	EXPECT_EQ(config_schema_add_ops(&schema, &desc, sizeof(desc)), 0);

	config_schema_free(&schema);

	END;
}

TEST(config_schema_get_op)
{
	START;

	config_schema_t schema = {0};
	config_schema_init(&schema, 1, ALLOC_STD);
	config_schema_op_desc_t desc = {0};
	config_schema_add_ops(&schema, &desc, sizeof(desc));

	EXPECT_NULL(config_schema_get_op(NULL, 0));
	log_set_quiet(0, 1);
	EXPECT_NULL(config_schema_get_op(&schema, schema.ops.cnt));
	log_set_quiet(0, 0);
	EXPECT_NOT_NULL(config_schema_get_op(&schema, 0));

	config_schema_free(&schema);

	END;
}

STEST(config_schema)
{
	SSTART;

	RUN(config_schema_init_allocation_failure);
	RUN(config_schema_init_free);
	RUN(config_schema_add_ops);
	RUN(config_schema_get_op);

	SEND;
}
