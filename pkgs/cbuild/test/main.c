#include "mem.h"
#include "test.h"

STEST(build_api);
STEST(config);
STEST(config_fs);
STEST(config_schema);
STEST(gen);
STEST(gen_cmake);
STEST(gen_make);
STEST(gen_none);
STEST(mod_base);
STEST(mod_cfg);
STEST(mod_drv);
STEST(mod_example);
STEST(mod_exe);
STEST(mod_lib);
STEST(mod_pkgs);
STEST(mod_test);
STEST(proj);
STEST(proj_cfg);
STEST(proj_gen);
STEST(proj_graph);
STEST(proj_utils);
STEST(proj_view);
STEST(registry);
STEST(vars);

TEST(cbuild)
{
	SSTART;
	RUN(build_api);
	RUN(config);
	RUN(config_fs);
	RUN(config_schema);
	RUN(gen);
	RUN(gen_cmake);
	RUN(gen_make);
	RUN(gen_none);
	RUN(mod_base);
	RUN(mod_cfg);
	RUN(mod_drv);
	RUN(mod_example);
	RUN(mod_exe);
	RUN(mod_lib);
	RUN(mod_pkgs);
	RUN(mod_test);
	RUN(proj);
	RUN(proj_cfg);
	RUN(proj_gen);
	RUN(proj_graph);
	RUN(proj_utils);
	RUN(proj_view);
	RUN(registry);
	RUN(vars);
	SEND;
}

int main(int argc, char **argv)
{
	c_print_init();

	t_runner_t runner;
	t_runner_config_t config = {.dst = DST_STD(), .wdst = WDST_STD()};
	int status		 = t_runner_init(&runner, config, argc, argv);
	if (status != 0) {
		return status < 0;
	}

	t_run(&runner, test_cbuild, 1);

	int ret = t_finish(&runner);

	mem_print_stats(&runner.mem_stats, DST_STD());

	if (mem_check_stats(&runner.mem_stats)) {
		ret = 1;
	}

	t_runner_free(&runner);
	return ret;
}
