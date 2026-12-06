#include "t_gen_common.h"

#include "log.h"
#include "path.h"
#include "test.h"

#define EXPECTED_PRE_LINK                                                                                                                  \
	"add_custom_command(TARGET ${PN}_${TN} PRE_LINK\n"                                                                                 \
	"\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\" VERBATIM)\n"

#define EXPECTED_TEST_TARGET                                                                                                               \
	"if(is_multi_config)\n"                                                                                                            \
	"\tset(ctest_config -C $<CONFIG>)\n"                                                                                               \
	"endif()\n"                                                                                                                        \
	"add_custom_target(cbuild-run-tests\n"                                                                                             \
	"\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure ${ctest_config}\n"                                                           \
	")\n"                                                                                                                              \
	"if(test_dependencies)\n"                                                                                                          \
	"\tadd_dependencies(cbuild-run-tests ${test_dependencies})\n"                                                                      \
	"endif()\n"                                                                                                                        \
	"\n"

#define EXPECTED_REPORT_VIEWER                                                                                                             \
	"\tfile(WRITE \"${CMAKE_CURRENT_BINARY_DIR}/open_report.cmake\" [=[\n"                                                             \
	"if(DEFINED ENV{CBUILD_LAUNCHER})\n"                                                                                               \
	"\texecute_process(COMMAND \"$ENV{CBUILD_LAUNCHER}\" --run open \"${report}\")\n"                                                  \
	"else()\n"                                                                                                                         \
	"\texecute_process(COMMAND open \"${report}\")\n"                                                                                  \
	"endif()\n"                                                                                                                        \
	"]=])\n"

typedef struct fail_after_s {
	uint cnt;
	uint fail;
} fail_after_t;

static void *fail_after_alloc(alloc_t *alloc, size_t size)
{
	fail_after_t *ctx = alloc->priv;
	if (ctx->cnt++ == ctx->fail) {
		return NULL;
	}

	return alloc_alloc_std(alloc, size);
}

TEST(gen_cmake_null)
{
	START;

	gen_driver_t drv = t_gen_driver(STRV("C"));

	EXPECT_EQ(drv.gen(&drv, NULL, STRV_NULL, STRV_NULL), 1);

	END;
}

TEST(gen_cmake_proj_build_dir)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_build_dir(&com, STRV("C")), 0);

	char buf[5120] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("tmp/build/CMakeLists.txt"), &tmp);
	EXPECT_STRN(tmp.data,
		    "cmake_minimum_required(VERSION 3.10)\n"
		    "\n"
		    "project( LANGUAGES C)\n"
		    "\n"
		    "option(OPEN \"Open HTML coverage report\" ON)\n"
		    "\n"
		    "set(ARCHS \"host\" CACHE STRING \"List of architectures to build\")\n"
		    "list(LENGTH ARCHS _arch_count)\n"
		    "set(CONFIGS \"Debug\" CACHE STRING \"List of configurations to build\")\n"
		    "list(LENGTH CONFIGS _config_count)\n"
		    "get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)\n"
		    "string(TOLOWER \"${CMAKE_SYSTEM_NAME}\" system)\n"
		    "\n"
		    "if(WIN32)\n"
		    "\tset(EXT_LIB .lib)\n"
		    "\tset(EXT_EXE .exe)\n"
		    "else()\n"
		    "\tset(EXT_LIB .a)\n"
		    "\tset(EXT_EXE )\n"
		    "endif()\n"
		    "\n"
		    "execute_process(\n"
		    "\tCOMMAND lcov --version\n"
		    "\tOUTPUT_VARIABLE lcov_version\n"
		    "\tERROR_QUIET\n"
		    ")\n"
		    "if(lcov_version MATCHES \"version ([2-9]|[1-9][0-9])\")\n"
		    "\tset(LCOV_IGNORE_UNUSED --ignore-errors unused)\n"
		    "else()\n"
		    "\tset(LCOV_IGNORE_UNUSED )\n"
		    "endif()\n"
		    "\n"
		    "if(is_multi_config)\n"
		    "\tset(CONFIG $<CONFIG>)\n"
		    "else()\n"
		    "\tset(CONFIG ${CMAKE_BUILD_TYPE})\n"
		    "endif()\n"
		    "set(CP ${CMAKE_COMMAND} -E copy)\n"
		    "set(DIR_PROJ ${CMAKE_SOURCE_DIR}/../../)\n"
		    "set(DIR_BUILD )\n"
		    "set(DIR_TMP ${DIR_PROJ}tmp/)\n"
		    "set(DIR_TMP_EXT ${DIR_TMP}ext/)\n"
		    "set(DIR_TMP_REP ${DIR_TMP}report/)\n"
		    "set(DIR_TMP_COV ${DIR_TMP_REP}cov/)\n"
		    "set(DIR_TMP_DL ${DIR_TMP}dl/)\n"
		    "\n",
		    1093);

	EXPECT_STRN(tmp.data + 1093,
		    "enable_testing()\n"
		    "\n"
		    "if(_arch_count GREATER 0 AND _config_count GREATER 0)\n"
		    "\tinclude(ExternalProject)\n"
		    "\tforeach(arch IN LISTS ARCHS)\n"
		    "\t\tif (CMAKE_GENERATOR MATCHES \"Visual Studio 17 2022\")\n"
		    "\t\t\tif(arch STREQUAL \"x86\")\n"
		    "\t\t\t\tset(ARGS_ARCH \"-A Win32\")\n"
		    "\t\t\telseif(arch STREQUAL \"host\")\n"
		    "\t\t\t\tset(ARGS_ARCH \"\")\n"
		    "\t\t\telse()\n"
		    "\t\t\t\tset(ARGS_ARCH \"-A ${arch}\")\n"
		    "\t\t\tendif()\n"
		    "\t\telse()\n"
		    "\t\t\tset(ARGS_ARCH \"-DARCH=${arch}\")\n"
		    "\t\tendif()\n"
		    "\n"
		    "\t\tif(is_multi_config)\n"
		    "\t\t\tlist(APPEND test_dependencies ${arch})\n"
		    "\t\t\tExternalProject_Add(${arch}\n"
		    "\t\t\t\tBUILD_ALWAYS TRUE\n"
		    "\t\t\t\tUSES_TERMINAL_BUILD TRUE\n"
		    "\t\t\t\tSOURCE_DIR ${CMAKE_SOURCE_DIR}\n"
		    "\t\t\t\tBINARY_DIR ${CMAKE_BINARY_DIR}/${arch}\n"
		    "\t\t\t\tINSTALL_COMMAND \"\"\n"
		    "\t\t\t\tCMAKE_ARGS -DARCHS= -DCONFIGS= ${ARGS_ARCH}\n"
		    "\t\t\t)\n"
		    "\t\t\tadd_test(\n"
		    "\t\t\t\tNAME ${arch}\n"
		    "\t\t\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --test-dir ${CMAKE_BINARY_DIR}/${arch} -C $<CONFIG>\n"
		    "\t\t\t)\n"
		    "\t\telse()\n"
		    "\t\t\tforeach(conf IN LISTS CONFIGS)\n"
		    "\t\t\t\tlist(APPEND test_dependencies ${arch}-${conf})\n"
		    "\t\t\t\tExternalProject_Add(${arch}-${conf}\n"
		    "\t\t\t\t\tBUILD_ALWAYS TRUE\n"
		    "\t\t\t\t\tUSES_TERMINAL_BUILD TRUE\n"
		    "\t\t\t\t\tSOURCE_DIR ${CMAKE_SOURCE_DIR}\n"
		    "\t\t\t\t\tBINARY_DIR ${CMAKE_BINARY_DIR}/${arch}-${conf}\n"
		    "\t\t\t\t\tINSTALL_COMMAND \"\"\n"
		    "\t\t\t\t\tCMAKE_ARGS -DARCHS= -DCONFIGS= ${ARGS_ARCH} -DCMAKE_BUILD_TYPE=${conf}\n"
		    "\t\t\t\t)\n"
		    "\t\t\t\tadd_test(\n"
		    "\t\t\t\t\tNAME ${arch}-${conf}\n"
		    "\t\t\t\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --test-dir ${CMAKE_BINARY_DIR}/${arch}-${conf}\n"
		    "\t\t\t\t)\n"
		    "\t\t\tendforeach()\n"
		    "\t\tendif()\n"
		    "\tendforeach()\n"
		    "else()\n"
		    "\tif (CMAKE_GENERATOR MATCHES \"Visual Studio 17 2022\")\n"
		    "\t\tif(CMAKE_GENERATOR_PLATFORM STREQUAL \"Win32\")\n"
		    "\t\t\tset(ARCH \"x86\")\n"
		    "\t\t\tset(ARGS_ARCH \"-A Win32\")\n"
		    "\t\telseif(CMAKE_GENERATOR_PLATFORM STREQUAL \"\")\n"
		    "\t\t\tset(ARCH \"host\")\n"
		    "\t\telse()\n"
		    "\t\t\tset(ARCH \"${CMAKE_GENERATOR_PLATFORM}\")\n"
		    "\t\t\tset(ARGS_ARCH \"-A ${CMAKE_GENERATOR_PLATFORM}\")\n"
		    "\t\tendif()\n"
		    "\tendif()\n"
		    "\n"
		    "\tset(DIR_OUT ${DIR_PROJ}bin/${ARCH}-${CONFIG}/)\n"
		    "\tset(DIR_OUT_INT ${CMAKE_BINARY_DIR})\n"
		    "\tset(DIR_OUT_LIB ${DIR_OUT}lib/)\n"
		    "\tset(DIR_OUT_DRV ${DIR_OUT}drivers/)\n"
		    "\tset(DIR_OUT_BIN ${DIR_OUT}bin/)\n"
		    "\tset(ABS_DIR_OUT_BIN ${DIR_OUT}bin/)\n"
		    "\tset(DIR_OUT_TST ${DIR_OUT}test/)\n"
		    "\n"
		    "\tif(CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\t\tif(ARCH STREQUAL \"x64\")\n"
		    "\t\t\tset(CMAKE_C_FLAGS \"-m64\")\n"
		    "\t\telseif(ARCH STREQUAL \"x86\")\n"
		    "\t\t\tset(CMAKE_C_FLAGS \"-m32\")\n"
		    "\t\tendif()\n"
		    "\tendif()\n"
		    "endif()\n"
		    "\n"
		    "" EXPECTED_TEST_TARGET ""
		    "if(CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\tfile(WRITE \"${CMAKE_CURRENT_BINARY_DIR}/reset_coverage.cmake\" [=[\n"
		    "file(GLOB_RECURSE counters \"${CMAKE_BINARY_DIR}/*.gcda\")\n"
		    "if(counters)\n"
		    "\tfile(REMOVE ${counters})\n"
		    "endif()\n"
		    "]=])\n"
		    "" EXPECTED_REPORT_VIEWER ""
		    "\tadd_custom_target(cov\n"
		    "\t\tCOMMAND ${CMAKE_COMMAND} -P \"${CMAKE_CURRENT_BINARY_DIR}/reset_coverage.cmake\"\n"
		    "\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure ${ctest_config}\n"
		    "\t\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_TMP_COV}\n"
		    "\t\tCOMMAND if [ -n \\\"$$\\(find ${CMAKE_BINARY_DIR} -name *.gcda\\)\\\" ]\\; then \n"
		    "\t\t\tlcov -q -c -o ${DIR_TMP_COV}lcov.info -d ${CMAKE_BINARY_DIR} ${LCOV_IGNORE_UNUSED} --exclude \\\"*/test/*\\\" "
		    "--exclude \\\"*/example/*\\\"\\;\n"
		    "\t\t\tgenhtml -q -o ${DIR_TMP_COV} ${DIR_TMP_COV}lcov.info\\;\n"
		    "\t\t\t[ \\\"${OPEN}\\\" = \\\"1\\\" ] && ${CMAKE_COMMAND} -Dreport=${DIR_TMP_COV}index.html -P "
		    "${CMAKE_CURRENT_BINARY_DIR}/open_report.cmake || true\\;\n"
		    "\t\tfi\n"
		    "\t\tWORKING_DIRECTORY ${CMAKE_BINARY_DIR}\n"
		    "\t)\n"
		    "\tif(test_dependencies)\n"
		    "\t\tadd_dependencies(cov ${test_dependencies})\n"
		    "\tendif()\n"
		    "endif()\n",
		    tmp.len - 1093);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_proj_empty)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_empty(&com, STRV("C")), 0);

	char buf[5120] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("CMakeLists.txt"), &tmp);
	EXPECT_STRN(tmp.data,
		    "cmake_minimum_required(VERSION 3.10)\n"
		    "\n"
		    "project( LANGUAGES C)\n"
		    "\n"
		    "option(OPEN \"Open HTML coverage report\" ON)\n"
		    "\n"
		    "set(ARCHS \"host\" CACHE STRING \"List of architectures to build\")\n"
		    "list(LENGTH ARCHS _arch_count)\n"
		    "set(CONFIGS \"Debug\" CACHE STRING \"List of configurations to build\")\n"
		    "list(LENGTH CONFIGS _config_count)\n"
		    "get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)\n"
		    "string(TOLOWER \"${CMAKE_SYSTEM_NAME}\" system)\n"
		    "\n"
		    "if(WIN32)\n"
		    "\tset(EXT_LIB .lib)\n"
		    "\tset(EXT_EXE .exe)\n"
		    "else()\n"
		    "\tset(EXT_LIB .a)\n"
		    "\tset(EXT_EXE )\n"
		    "endif()\n"
		    "\n"
		    "execute_process(\n"
		    "\tCOMMAND lcov --version\n"
		    "\tOUTPUT_VARIABLE lcov_version\n"
		    "\tERROR_QUIET\n"
		    ")\n"
		    "if(lcov_version MATCHES \"version ([2-9]|[1-9][0-9])\")\n"
		    "\tset(LCOV_IGNORE_UNUSED --ignore-errors unused)\n"
		    "else()\n"
		    "\tset(LCOV_IGNORE_UNUSED )\n"
		    "endif()\n"
		    "\n"
		    "if(is_multi_config)\n"
		    "\tset(CONFIG $<CONFIG>)\n"
		    "else()\n"
		    "\tset(CONFIG ${CMAKE_BUILD_TYPE})\n"
		    "endif()\n"
		    "set(CP ${CMAKE_COMMAND} -E copy)\n"
		    "set(DIR_PROJ ${CMAKE_SOURCE_DIR}/)\n"
		    "set(DIR_BUILD )\n"
		    "set(DIR_TMP ${DIR_PROJ}tmp/)\n"
		    "set(DIR_TMP_EXT ${DIR_TMP}ext/)\n"
		    "set(DIR_TMP_REP ${DIR_TMP}report/)\n"
		    "set(DIR_TMP_COV ${DIR_TMP_REP}cov/)\n"
		    "set(DIR_TMP_DL ${DIR_TMP}dl/)\n"
		    "\n",
		    1087);

	EXPECT_STRN(tmp.data + 1087,
		    "enable_testing()\n"
		    "\n"
		    "if(_arch_count GREATER 0 AND _config_count GREATER 0)\n"
		    "\tinclude(ExternalProject)\n"
		    "\tforeach(arch IN LISTS ARCHS)\n"
		    "\t\tif (CMAKE_GENERATOR MATCHES \"Visual Studio 17 2022\")\n"
		    "\t\t\tif(arch STREQUAL \"x86\")\n"
		    "\t\t\t\tset(ARGS_ARCH \"-A Win32\")\n"
		    "\t\t\telseif(arch STREQUAL \"host\")\n"
		    "\t\t\t\tset(ARGS_ARCH \"\")\n"
		    "\t\t\telse()\n"
		    "\t\t\t\tset(ARGS_ARCH \"-A ${arch}\")\n"
		    "\t\t\tendif()\n"
		    "\t\telse()\n"
		    "\t\t\tset(ARGS_ARCH \"-DARCH=${arch}\")\n"
		    "\t\tendif()\n"
		    "\n"
		    "\t\tif(is_multi_config)\n"
		    "\t\t\tlist(APPEND test_dependencies ${arch})\n"
		    "\t\t\tExternalProject_Add(${arch}\n"
		    "\t\t\t\tBUILD_ALWAYS TRUE\n"
		    "\t\t\t\tUSES_TERMINAL_BUILD TRUE\n"
		    "\t\t\t\tSOURCE_DIR ${CMAKE_SOURCE_DIR}\n"
		    "\t\t\t\tBINARY_DIR ${CMAKE_BINARY_DIR}/${arch}\n"
		    "\t\t\t\tINSTALL_COMMAND \"\"\n"
		    "\t\t\t\tCMAKE_ARGS -DARCHS= -DCONFIGS= ${ARGS_ARCH}\n"
		    "\t\t\t)\n"
		    "\t\t\tadd_test(\n"
		    "\t\t\t\tNAME ${arch}\n"
		    "\t\t\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --test-dir ${CMAKE_BINARY_DIR}/${arch} -C $<CONFIG>\n"
		    "\t\t\t)\n"
		    "\t\telse()\n"
		    "\t\t\tforeach(conf IN LISTS CONFIGS)\n"
		    "\t\t\t\tlist(APPEND test_dependencies ${arch}-${conf})\n"
		    "\t\t\t\tExternalProject_Add(${arch}-${conf}\n"
		    "\t\t\t\t\tBUILD_ALWAYS TRUE\n"
		    "\t\t\t\t\tUSES_TERMINAL_BUILD TRUE\n"
		    "\t\t\t\t\tSOURCE_DIR ${CMAKE_SOURCE_DIR}\n"
		    "\t\t\t\t\tBINARY_DIR ${CMAKE_BINARY_DIR}/${arch}-${conf}\n"
		    "\t\t\t\t\tINSTALL_COMMAND \"\"\n"
		    "\t\t\t\t\tCMAKE_ARGS -DARCHS= -DCONFIGS= ${ARGS_ARCH} -DCMAKE_BUILD_TYPE=${conf}\n"
		    "\t\t\t\t)\n"
		    "\t\t\t\tadd_test(\n"
		    "\t\t\t\t\tNAME ${arch}-${conf}\n"
		    "\t\t\t\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --test-dir ${CMAKE_BINARY_DIR}/${arch}-${conf}\n"
		    "\t\t\t\t)\n"
		    "\t\t\tendforeach()\n"
		    "\t\tendif()\n"
		    "\tendforeach()\n"
		    "else()\n"
		    "\tif (CMAKE_GENERATOR MATCHES \"Visual Studio 17 2022\")\n"
		    "\t\tif(CMAKE_GENERATOR_PLATFORM STREQUAL \"Win32\")\n"
		    "\t\t\tset(ARCH \"x86\")\n"
		    "\t\t\tset(ARGS_ARCH \"-A Win32\")\n"
		    "\t\telseif(CMAKE_GENERATOR_PLATFORM STREQUAL \"\")\n"
		    "\t\t\tset(ARCH \"host\")\n"
		    "\t\telse()\n"
		    "\t\t\tset(ARCH \"${CMAKE_GENERATOR_PLATFORM}\")\n"
		    "\t\t\tset(ARGS_ARCH \"-A ${CMAKE_GENERATOR_PLATFORM}\")\n"
		    "\t\tendif()\n"
		    "\tendif()\n"
		    "\n"
		    "\tset(DIR_OUT ${DIR_PROJ}bin/${ARCH}-${CONFIG}/)\n"
		    "\tset(DIR_OUT_INT ${CMAKE_BINARY_DIR})\n"
		    "\tset(DIR_OUT_LIB ${DIR_OUT}lib/)\n"
		    "\tset(DIR_OUT_DRV ${DIR_OUT}drivers/)\n"
		    "\tset(DIR_OUT_BIN ${DIR_OUT}bin/)\n"
		    "\tset(ABS_DIR_OUT_BIN ${DIR_OUT}bin/)\n"
		    "\tset(DIR_OUT_TST ${DIR_OUT}test/)\n"
		    "\n"
		    "\tif(CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\t\tif(ARCH STREQUAL \"x64\")\n"
		    "\t\t\tset(CMAKE_C_FLAGS \"-m64\")\n"
		    "\t\telseif(ARCH STREQUAL \"x86\")\n"
		    "\t\t\tset(CMAKE_C_FLAGS \"-m32\")\n"
		    "\t\tendif()\n"
		    "\tendif()\n"
		    "endif()\n"
		    "\n"
		    "" EXPECTED_TEST_TARGET ""
		    "if(CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\tfile(WRITE \"${CMAKE_CURRENT_BINARY_DIR}/reset_coverage.cmake\" [=[\n"
		    "file(GLOB_RECURSE counters \"${CMAKE_BINARY_DIR}/*.gcda\")\n"
		    "if(counters)\n"
		    "\tfile(REMOVE ${counters})\n"
		    "endif()\n"
		    "]=])\n"
		    "" EXPECTED_REPORT_VIEWER ""
		    "\tadd_custom_target(cov\n"
		    "\t\tCOMMAND ${CMAKE_COMMAND} -P \"${CMAKE_CURRENT_BINARY_DIR}/reset_coverage.cmake\"\n"
		    "\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure ${ctest_config}\n"
		    "\t\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_TMP_COV}\n"
		    "\t\tCOMMAND if [ -n \\\"$$\\(find ${CMAKE_BINARY_DIR} -name *.gcda\\)\\\" ]\\; then \n"
		    "\t\t\tlcov -q -c -o ${DIR_TMP_COV}lcov.info -d ${CMAKE_BINARY_DIR} ${LCOV_IGNORE_UNUSED} --exclude \\\"*/test/*\\\" "
		    "--exclude \\\"*/example/*\\\"\\;\n"
		    "\t\t\tgenhtml -q -o ${DIR_TMP_COV} ${DIR_TMP_COV}lcov.info\\;\n"
		    "\t\t\t[ \\\"${OPEN}\\\" = \\\"1\\\" ] && ${CMAKE_COMMAND} -Dreport=${DIR_TMP_COV}index.html -P "
		    "${CMAKE_CURRENT_BINARY_DIR}/open_report.cmake || true\\;\n"
		    "\t\tfi\n"
		    "\t\tWORKING_DIRECTORY ${CMAKE_BINARY_DIR}\n"
		    "\t)\n"
		    "\tif(test_dependencies)\n"
		    "\t\tadd_dependencies(cov ${test_dependencies})\n"
		    "\tendif()\n"
		    "endif()\n",
		    tmp.len - 1087);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_proj_name)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_name(&com, STRV("C")), 0);

	char buf[5120] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("CMakeLists.txt"), &tmp);
	EXPECT_STRN(tmp.data,
		    "cmake_minimum_required(VERSION 3.10)\n"
		    "\n"
		    "project(proj LANGUAGES C)\n"
		    "\n"
		    "option(OPEN \"Open HTML coverage report\" ON)\n"
		    "\n"
		    "set(ARCHS \"host\" CACHE STRING \"List of architectures to build\")\n"
		    "list(LENGTH ARCHS _arch_count)\n"
		    "set(CONFIGS \"Debug\" CACHE STRING \"List of configurations to build\")\n"
		    "list(LENGTH CONFIGS _config_count)\n"
		    "get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)\n"
		    "string(TOLOWER \"${CMAKE_SYSTEM_NAME}\" system)\n"
		    "\n"
		    "if(WIN32)\n"
		    "\tset(EXT_LIB .lib)\n"
		    "\tset(EXT_EXE .exe)\n"
		    "else()\n"
		    "\tset(EXT_LIB .a)\n"
		    "\tset(EXT_EXE )\n"
		    "endif()\n"
		    "\n"
		    "execute_process(\n"
		    "\tCOMMAND lcov --version\n"
		    "\tOUTPUT_VARIABLE lcov_version\n"
		    "\tERROR_QUIET\n"
		    ")\n"
		    "if(lcov_version MATCHES \"version ([2-9]|[1-9][0-9])\")\n"
		    "\tset(LCOV_IGNORE_UNUSED --ignore-errors unused)\n"
		    "else()\n"
		    "\tset(LCOV_IGNORE_UNUSED )\n"
		    "endif()\n"
		    "\n"
		    "if(is_multi_config)\n"
		    "\tset(CONFIG $<CONFIG>)\n"
		    "else()\n"
		    "\tset(CONFIG ${CMAKE_BUILD_TYPE})\n"
		    "endif()\n"
		    "set(CP ${CMAKE_COMMAND} -E copy)\n"
		    "set(DIR_PROJ ${CMAKE_SOURCE_DIR}/)\n"
		    "set(DIR_BUILD )\n"
		    "set(DIR_TMP ${DIR_PROJ}tmp/)\n"
		    "set(DIR_TMP_EXT ${DIR_TMP}ext/)\n"
		    "set(DIR_TMP_REP ${DIR_TMP}report/)\n"
		    "set(DIR_TMP_COV ${DIR_TMP_REP}cov/)\n"
		    "set(DIR_TMP_DL ${DIR_TMP}dl/)\n"
		    "\n",
		    1091);

	EXPECT_STRN(tmp.data + 1091,
		    "enable_testing()\n"
		    "\n"
		    "if(_arch_count GREATER 0 AND _config_count GREATER 0)\n"
		    "\tinclude(ExternalProject)\n"
		    "\tforeach(arch IN LISTS ARCHS)\n"
		    "\t\tif (CMAKE_GENERATOR MATCHES \"Visual Studio 17 2022\")\n"
		    "\t\t\tif(arch STREQUAL \"x86\")\n"
		    "\t\t\t\tset(ARGS_ARCH \"-A Win32\")\n"
		    "\t\t\telseif(arch STREQUAL \"host\")\n"
		    "\t\t\t\tset(ARGS_ARCH \"\")\n"
		    "\t\t\telse()\n"
		    "\t\t\t\tset(ARGS_ARCH \"-A ${arch}\")\n"
		    "\t\t\tendif()\n"
		    "\t\telse()\n"
		    "\t\t\tset(ARGS_ARCH \"-DARCH=${arch}\")\n"
		    "\t\tendif()\n"
		    "\n"
		    "\t\tif(is_multi_config)\n"
		    "\t\t\tlist(APPEND test_dependencies ${arch})\n"
		    "\t\t\tExternalProject_Add(${arch}\n"
		    "\t\t\t\tBUILD_ALWAYS TRUE\n"
		    "\t\t\t\tUSES_TERMINAL_BUILD TRUE\n"
		    "\t\t\t\tSOURCE_DIR ${CMAKE_SOURCE_DIR}\n"
		    "\t\t\t\tBINARY_DIR ${CMAKE_BINARY_DIR}/${arch}\n"
		    "\t\t\t\tINSTALL_COMMAND \"\"\n"
		    "\t\t\t\tCMAKE_ARGS -DARCHS= -DCONFIGS= ${ARGS_ARCH}\n"
		    "\t\t\t)\n"
		    "\t\t\tadd_test(\n"
		    "\t\t\t\tNAME ${arch}\n"
		    "\t\t\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --test-dir ${CMAKE_BINARY_DIR}/${arch} -C $<CONFIG>\n"
		    "\t\t\t)\n"
		    "\t\telse()\n"
		    "\t\t\tforeach(conf IN LISTS CONFIGS)\n"
		    "\t\t\t\tlist(APPEND test_dependencies ${arch}-${conf})\n"
		    "\t\t\t\tExternalProject_Add(${arch}-${conf}\n"
		    "\t\t\t\t\tBUILD_ALWAYS TRUE\n"
		    "\t\t\t\t\tUSES_TERMINAL_BUILD TRUE\n"
		    "\t\t\t\t\tSOURCE_DIR ${CMAKE_SOURCE_DIR}\n"
		    "\t\t\t\t\tBINARY_DIR ${CMAKE_BINARY_DIR}/${arch}-${conf}\n"
		    "\t\t\t\t\tINSTALL_COMMAND \"\"\n"
		    "\t\t\t\t\tCMAKE_ARGS -DARCHS= -DCONFIGS= ${ARGS_ARCH} -DCMAKE_BUILD_TYPE=${conf}\n"
		    "\t\t\t\t)\n"
		    "\t\t\t\tadd_test(\n"
		    "\t\t\t\t\tNAME ${arch}-${conf}\n"
		    "\t\t\t\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --test-dir ${CMAKE_BINARY_DIR}/${arch}-${conf}\n"
		    "\t\t\t\t)\n"
		    "\t\t\tendforeach()\n"
		    "\t\tendif()\n"
		    "\tendforeach()\n"
		    "else()\n"
		    "\tif (CMAKE_GENERATOR MATCHES \"Visual Studio 17 2022\")\n"
		    "\t\tif(CMAKE_GENERATOR_PLATFORM STREQUAL \"Win32\")\n"
		    "\t\t\tset(ARCH \"x86\")\n"
		    "\t\t\tset(ARGS_ARCH \"-A Win32\")\n"
		    "\t\telseif(CMAKE_GENERATOR_PLATFORM STREQUAL \"\")\n"
		    "\t\t\tset(ARCH \"host\")\n"
		    "\t\telse()\n"
		    "\t\t\tset(ARCH \"${CMAKE_GENERATOR_PLATFORM}\")\n"
		    "\t\t\tset(ARGS_ARCH \"-A ${CMAKE_GENERATOR_PLATFORM}\")\n"
		    "\t\tendif()\n"
		    "\tendif()\n"
		    "\n"
		    "\tset(DIR_OUT ${DIR_PROJ}bin/${ARCH}-${CONFIG}/)\n"
		    "\tset(DIR_OUT_INT ${CMAKE_BINARY_DIR})\n"
		    "\tset(DIR_OUT_LIB ${DIR_OUT}lib/)\n"
		    "\tset(DIR_OUT_DRV ${DIR_OUT}drivers/)\n"
		    "\tset(DIR_OUT_BIN ${DIR_OUT}bin/)\n"
		    "\tset(ABS_DIR_OUT_BIN ${DIR_OUT}bin/)\n"
		    "\tset(DIR_OUT_TST ${DIR_OUT}test/)\n"
		    "\n"
		    "\tif(CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\t\tif(ARCH STREQUAL \"x64\")\n"
		    "\t\t\tset(CMAKE_C_FLAGS \"-m64\")\n"
		    "\t\telseif(ARCH STREQUAL \"x86\")\n"
		    "\t\t\tset(CMAKE_C_FLAGS \"-m32\")\n"
		    "\t\tendif()\n"
		    "\tendif()\n"
		    "endif()\n"
		    "\n"
		    "" EXPECTED_TEST_TARGET ""
		    "if(CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\tfile(WRITE \"${CMAKE_CURRENT_BINARY_DIR}/reset_coverage.cmake\" [=[\n"
		    "file(GLOB_RECURSE counters \"${CMAKE_BINARY_DIR}/*.gcda\")\n"
		    "if(counters)\n"
		    "\tfile(REMOVE ${counters})\n"
		    "endif()\n"
		    "]=])\n"
		    "" EXPECTED_REPORT_VIEWER ""
		    "\tadd_custom_target(cov\n"
		    "\t\tCOMMAND ${CMAKE_COMMAND} -P \"${CMAKE_CURRENT_BINARY_DIR}/reset_coverage.cmake\"\n"
		    "\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure ${ctest_config}\n"
		    "\t\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_TMP_COV}\n"
		    "\t\tCOMMAND if [ -n \\\"$$\\(find ${CMAKE_BINARY_DIR} -name *.gcda\\)\\\" ]\\; then \n"
		    "\t\t\tlcov -q -c -o ${DIR_TMP_COV}lcov.info -d ${CMAKE_BINARY_DIR} ${LCOV_IGNORE_UNUSED} --exclude \\\"*/test/*\\\" "
		    "--exclude \\\"*/example/*\\\"\\;\n"
		    "\t\t\tgenhtml -q -o ${DIR_TMP_COV} ${DIR_TMP_COV}lcov.info\\;\n"
		    "\t\t\t[ \\\"${OPEN}\\\" = \\\"1\\\" ] && ${CMAKE_COMMAND} -Dreport=${DIR_TMP_COV}index.html -P "
		    "${CMAKE_CURRENT_BINARY_DIR}/open_report.cmake || true\\;\n"
		    "\t\tfi\n"
		    "\t\tWORKING_DIRECTORY ${CMAKE_BINARY_DIR}\n"
		    "\t)\n"
		    "\tif(test_dependencies)\n"
		    "\t\tadd_dependencies(cov ${test_dependencies})\n"
		    "\tendif()\n"
		    "endif()\n",
		    tmp.len - 1091);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_proj_unknown)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_unknown(&com, STRV("C")), 0);

	char buf[7168] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("CMakeLists.txt"), &tmp);
	EXPECT_STRN(tmp.data,
		    "cmake_minimum_required(VERSION 3.10)\n"
		    "\n"
		    "project( LANGUAGES C)\n"
		    "\n"
		    "option(OPEN \"Open HTML coverage report\" ON)\n"
		    "\n"
		    "set(ARCHS \"host\" CACHE STRING \"List of architectures to build\")\n"
		    "list(LENGTH ARCHS _arch_count)\n"
		    "set(CONFIGS \"Debug\" CACHE STRING \"List of configurations to build\")\n"
		    "list(LENGTH CONFIGS _config_count)\n"
		    "get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)\n"
		    "string(TOLOWER \"${CMAKE_SYSTEM_NAME}\" system)\n"
		    "\n"
		    "if(WIN32)\n"
		    "\tset(EXT_LIB .lib)\n"
		    "\tset(EXT_EXE .exe)\n"
		    "else()\n"
		    "\tset(EXT_LIB .a)\n"
		    "\tset(EXT_EXE )\n"
		    "endif()\n"
		    "\n"
		    "execute_process(\n"
		    "\tCOMMAND lcov --version\n"
		    "\tOUTPUT_VARIABLE lcov_version\n"
		    "\tERROR_QUIET\n"
		    ")\n"
		    "if(lcov_version MATCHES \"version ([2-9]|[1-9][0-9])\")\n"
		    "\tset(LCOV_IGNORE_UNUSED --ignore-errors unused)\n"
		    "else()\n"
		    "\tset(LCOV_IGNORE_UNUSED )\n"
		    "endif()\n"
		    "\n"
		    "if(is_multi_config)\n"
		    "\tset(CONFIG $<CONFIG>)\n"
		    "else()\n"
		    "\tset(CONFIG ${CMAKE_BUILD_TYPE})\n"
		    "endif()\n"
		    "set(CP ${CMAKE_COMMAND} -E copy)\n"
		    "set(DIR_PROJ ${CMAKE_SOURCE_DIR}/)\n"
		    "set(DIR_BUILD )\n"
		    "set(DIR_TMP ${DIR_PROJ}tmp/)\n"
		    "set(DIR_TMP_EXT ${DIR_TMP}ext/)\n"
		    "set(DIR_TMP_REP ${DIR_TMP}report/)\n"
		    "set(DIR_TMP_COV ${DIR_TMP_REP}cov/)\n"
		    "set(DIR_TMP_DL ${DIR_TMP}dl/)\n"
		    "\n",
		    1087);

	EXPECT_STRN(tmp.data + 1087,
		    "enable_testing()\n"
		    "\n"
		    "if(_arch_count GREATER 0 AND _config_count GREATER 0)\n"
		    "\tinclude(ExternalProject)\n"
		    "\tforeach(arch IN LISTS ARCHS)\n"
		    "\t\tif (CMAKE_GENERATOR MATCHES \"Visual Studio 17 2022\")\n"
		    "\t\t\tif(arch STREQUAL \"x86\")\n"
		    "\t\t\t\tset(ARGS_ARCH \"-A Win32\")\n"
		    "\t\t\telseif(arch STREQUAL \"host\")\n"
		    "\t\t\t\tset(ARGS_ARCH \"\")\n"
		    "\t\t\telse()\n"
		    "\t\t\t\tset(ARGS_ARCH \"-A ${arch}\")\n"
		    "\t\t\tendif()\n"
		    "\t\telse()\n"
		    "\t\t\tset(ARGS_ARCH \"-DARCH=${arch}\")\n"
		    "\t\tendif()\n"
		    "\n"
		    "\t\tif(is_multi_config)\n"
		    "\t\t\tlist(APPEND test_dependencies ${arch})\n"
		    "\t\t\tExternalProject_Add(${arch}\n"
		    "\t\t\t\tBUILD_ALWAYS TRUE\n"
		    "\t\t\t\tUSES_TERMINAL_BUILD TRUE\n"
		    "\t\t\t\tSOURCE_DIR ${CMAKE_SOURCE_DIR}\n"
		    "\t\t\t\tBINARY_DIR ${CMAKE_BINARY_DIR}/${arch}\n"
		    "\t\t\t\tINSTALL_COMMAND \"\"\n"
		    "\t\t\t\tCMAKE_ARGS -DARCHS= -DCONFIGS= ${ARGS_ARCH}\n"
		    "\t\t\t)\n"
		    "\t\t\tadd_test(\n"
		    "\t\t\t\tNAME ${arch}\n"
		    "\t\t\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --test-dir ${CMAKE_BINARY_DIR}/${arch} -C $<CONFIG>\n"
		    "\t\t\t)\n"
		    "\t\telse()\n"
		    "\t\t\tforeach(conf IN LISTS CONFIGS)\n"
		    "\t\t\t\tlist(APPEND test_dependencies ${arch}-${conf})\n"
		    "\t\t\t\tExternalProject_Add(${arch}-${conf}\n"
		    "\t\t\t\t\tBUILD_ALWAYS TRUE\n"
		    "\t\t\t\t\tUSES_TERMINAL_BUILD TRUE\n"
		    "\t\t\t\t\tSOURCE_DIR ${CMAKE_SOURCE_DIR}\n"
		    "\t\t\t\t\tBINARY_DIR ${CMAKE_BINARY_DIR}/${arch}-${conf}\n"
		    "\t\t\t\t\tINSTALL_COMMAND \"\"\n"
		    "\t\t\t\t\tCMAKE_ARGS -DARCHS= -DCONFIGS= ${ARGS_ARCH} -DCMAKE_BUILD_TYPE=${conf}\n"
		    "\t\t\t\t)\n"
		    "\t\t\t\tadd_test(\n"
		    "\t\t\t\t\tNAME ${arch}-${conf}\n"
		    "\t\t\t\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --test-dir ${CMAKE_BINARY_DIR}/${arch}-${conf}\n"
		    "\t\t\t\t)\n"
		    "\t\t\tendforeach()\n"
		    "\t\tendif()\n"
		    "\tendforeach()\n"
		    "else()\n"
		    "\tif (CMAKE_GENERATOR MATCHES \"Visual Studio 17 2022\")\n"
		    "\t\tif(CMAKE_GENERATOR_PLATFORM STREQUAL \"Win32\")\n"
		    "\t\t\tset(ARCH \"x86\")\n"
		    "\t\t\tset(ARGS_ARCH \"-A Win32\")\n"
		    "\t\telseif(CMAKE_GENERATOR_PLATFORM STREQUAL \"\")\n"
		    "\t\t\tset(ARCH \"host\")\n"
		    "\t\telse()\n"
		    "\t\t\tset(ARCH \"${CMAKE_GENERATOR_PLATFORM}\")\n"
		    "\t\t\tset(ARGS_ARCH \"-A ${CMAKE_GENERATOR_PLATFORM}\")\n"
		    "\t\tendif()\n"
		    "\tendif()\n"
		    "\n"
		    "\tset(DIR_OUT ${DIR_PROJ}bin/${ARCH}-${CONFIG}/)\n"
		    "\tset(DIR_OUT_INT ${CMAKE_BINARY_DIR})\n"
		    "\tset(DIR_OUT_LIB ${DIR_OUT}lib/)\n"
		    "\tset(DIR_OUT_DRV ${DIR_OUT}drivers/)\n"
		    "\tset(DIR_OUT_BIN ${DIR_OUT}bin/)\n"
		    "\tset(ABS_DIR_OUT_BIN ${DIR_OUT}bin/)\n"
		    "\tset(DIR_OUT_TST ${DIR_OUT}test/)\n"
		    "\n"
		    "\tif(CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\t\tif(ARCH STREQUAL \"x64\")\n"
		    "\t\t\tset(CMAKE_C_FLAGS \"-m64\")\n"
		    "\t\telseif(ARCH STREQUAL \"x86\")\n"
		    "\t\t\tset(CMAKE_C_FLAGS \"-m32\")\n"
		    "\t\tendif()\n"
		    "\tendif()\n"
		    "\tset(cbuild_progress_script \"${CMAKE_CURRENT_BINARY_DIR}/cbuild_progress.cmake\")\n"
		    "\tfile(WRITE \"${cbuild_progress_script}\" [=[\n"
		    "if(\"$ENV{CBUILD_PROGRESS}\" STREQUAL \"1\")\n"
		    "\tmessage(STATUS \"CBUILD_TARGET ${target}\")\n"
		    "endif()\n"
		    "]=])\n"
		    "\n"
		    "\tinclude(pkg.cmake)\n",
		    2443);

	EXPECT_STRN(tmp.data + 3530,
		    "\tif(cbuild_tests)\n"
		    "\t\tset(test_file \"${CMAKE_CURRENT_BINARY_DIR}/cbuild_tests.cmake\")\n"
		    "\t\tset_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES \"${test_file}\")\n"
		    "\t\tif(is_multi_config)\n"
		    "\t\t\tfile(WRITE \"${test_file}\" [=[\n"
		    "string(TOLOWER \"${CTEST_CONFIGURATION_TYPE}\" config)\n"
		    "set(config_file \"${CMAKE_CURRENT_LIST_DIR}/cbuild_tests-${config}.cmake\")\n"
		    "if(EXISTS \"${config_file}\")\n"
		    "\tinclude(\"${config_file}\")\n"
		    "else()\n"
		    "]=])\n"
		    "\t\t\tforeach(name IN LISTS test_dependencies)\n"
		    "\t\t\t\tfile(APPEND \"${test_file}\" \"  add_test([=[${name}]=] NOT_AVAILABLE)\\n\")\n"
		    "\t\t\tendforeach()\n"
		    "\t\t\tfile(APPEND \"${test_file}\" \"endif()\\n\")\n"
		    "\t\t\tset(test_file \"${CMAKE_CURRENT_BINARY_DIR}/cbuild_tests-$<LOWER_CASE:$<CONFIG>>.cmake\")\n"
		    "\t\tendif()\n"
		    "\t\tstring(CONCAT test_commands [=[\n"
		    "function(cbuild_add_test name program)\n"
		    "\tif(DEFINED ENV{CBUILD_LAUNCHER})\n"
		    "\t\tadd_test(\"${name}\" \"$ENV{CBUILD_LAUNCHER}\" --run \"${program}\")\n"
		    "\telse()\n"
		    "\t\tadd_test(\"${name}\" \"${program}\")\n"
		    "\tendif()\n"
		    "endfunction()\n"
		    "]=] \"${cbuild_tests}\")\n"
		    "\t\tfile(GENERATE OUTPUT \"${test_file}\" CONTENT \"${test_commands}\")\n"
		    "\tendif()\n"
		    "endif()\n"
		    "\n"
		    "" EXPECTED_TEST_TARGET ""
		    "if(CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\tfile(WRITE \"${CMAKE_CURRENT_BINARY_DIR}/reset_coverage.cmake\" [=[\n"
		    "file(GLOB_RECURSE counters \"${CMAKE_BINARY_DIR}/*.gcda\")\n"
		    "if(counters)\n"
		    "\tfile(REMOVE ${counters})\n"
		    "endif()\n"
		    "]=])\n"
		    "" EXPECTED_REPORT_VIEWER ""
		    "\tadd_custom_target(cov\n"
		    "\t\tCOMMAND ${CMAKE_COMMAND} -P \"${CMAKE_CURRENT_BINARY_DIR}/reset_coverage.cmake\"\n"
		    "\t\tCOMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure ${ctest_config}\n"
		    "\t\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_TMP_COV}\n"
		    "\t\tCOMMAND if [ -n \\\"$$\\(find ${CMAKE_BINARY_DIR} -name *.gcda\\)\\\" ]\\; then \n"
		    "\t\t\tlcov -q -c -o ${DIR_TMP_COV}lcov.info -d ${CMAKE_BINARY_DIR} ${LCOV_IGNORE_UNUSED} --exclude \\\"*/test/*\\\" "
		    "--exclude \\\"*/example/*\\\"\\;\n"
		    "\t\t\tgenhtml -q -o ${DIR_TMP_COV} ${DIR_TMP_COV}lcov.info\\;\n"
		    "\t\t\t[ \\\"${OPEN}\\\" = \\\"1\\\" ] && ${CMAKE_COMMAND} -Dreport=${DIR_TMP_COV}index.html -P "
		    "${CMAKE_CURRENT_BINARY_DIR}/open_report.cmake || true\\;\n"
		    "\t\tfi\n"
		    "\t\tWORKING_DIRECTORY ${CMAKE_BINARY_DIR}\n"
		    "\t)\n"
		    "\tif(test_dependencies)\n"
		    "\t\tadd_dependencies(cov ${test_dependencies})\n"
		    "\tendif()\n"
		    "endif()\n",
		    tmp.len - 3530);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"pkg\")\n"
		    "\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_proj_exe)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_exe(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"pkg\")\n"
		    "set(TGT_OUT ${DIR_OUT_BIN})\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE bin/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_proj_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_lib(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"pkg\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_proj_local_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_local_lib(&com, STRV("C")), 0);
	str_t out = strz(256);
	EXPECT_EQ(fs_reads(&com.fs, STRV("build/CMakeLists.txt"), &out), 0);
	EXPECT_NOT_NULL(strv_find(STRVS(out), STRV("include(local/math/pkg.cmake)\n")));
	EXPECT_EQ(fs_reads(&com.fs, STRV("build/local/math/pkg.cmake"), &out), 0);
	EXPECT_NOT_NULL(strv_find(STRVS(out), STRV("set(DIR_PKG \"/external/math/\")\n")));

	str_free(&out);
	t_gen_free(&com);
	END;
}

TEST(gen_cmake_proj_ext)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_ext(&com, STRV("C")), 0);

	char buf[3072] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(${PN}_URI url)\n"
		    "set(${PN}_URI_FILE )\n"
		    "set(${PN}_URI_NAME )\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(PKG_URI ${${PN}_URI})\n"
		    "set(PKG_URI_FILE ${${PN}_URI_FILE})\n"
		    "set(PKG_URI_NAME ${${PN}_URI_NAME})\n"
		    "set(PKG_URI_ROOT ${${PN}_URI_ROOT})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "set(DIR_TMP_EXT_PKG ${DIR_TMP_EXT}${PKG_DIR})\n"
		    "set(DIR_TMP_EXT_PKG_SRC ${DIR_TMP_EXT_PKG}${PKG_URI_NAME}-src/)\n"
		    "set(DIR_TMP_EXT_PKG_SRC_ROOT ${DIR_TMP_EXT_PKG_SRC}${PKG_URI_ROOT})\n"
		    "set(DIR_TMP_EXT_PKG_BUILD ${DIR_TMP_EXT_PKG}${PKG_URI_NAME}-build-${ARCH}-${CONFIG}/)\n"
		    "\n"
		    "set(TN \"pkg\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT ${DIR_OUT_EXT})\n"
		    "set(TGT_PREP )\n"
		    "set(TGT_CONF )\n"
		    "set(TGT_COMP )\n"
		    "set(TGT_INST )\n"
		    "set(TGT_TGT )\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "if(NOT EXISTS ${DIR_TMP_DL}${PKG_URI_FILE})\n"
		    "\tfile(DOWNLOAD ${PKG_URI} ${DIR_TMP_DL}${PKG_URI_FILE}\n"
		    "\t\tSHOW_PROGRESS\n"
		    ")\n"
		    "endif()\n"
		    "file(ARCHIVE_EXTRACT INPUT \"${DIR_TMP_DL}${PKG_URI_FILE}\" DESTINATION \"${DIR_TMP_EXT_PKG_SRC}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_proj_test)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_test(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"pkg\")\n"
		    "set(TGT_OUT ${DIR_OUT_TST})\n"
		    "set(DIR_OUT_TST_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "list(APPEND test_dependencies ${PN}_${TN})\n"
		    "string(APPEND cbuild_tests \"cbuild_add_test([=[${PN}_${TN}]=] [=[$<TARGET_FILE:${PN}_${TN}>]=])\\n\")\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE test/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"pkg\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_exe)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_exe(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_BIN})\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}src/*.h ${DIR_PKG}src/*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"src/(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}src/${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY ${DIR_PROJ}bin/${ARCH}-Debug/bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG ${DIR_PROJ}bin/${ARCH}-Debug/bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE ${DIR_PROJ}bin/${ARCH}-Release/bin/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_exe_inc_priv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_exe_inc_priv(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_BIN})\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PRIVATE ${DIR_PKG}src)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE bin/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_exe_out)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_exe_out(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT exes)\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE bin/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_exe_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_exe_lib(&com, STRV("C")), 0);

	char buf[2560] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"exe\")\n"
		    "set(TGT_OUT ${DIR_OUT_BIN})\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_link_libraries(${PN}_${TN} PRIVATE _lib)\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE bin/\n"
		    ")\n"
		    "set(TN \"lib\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c ${DIR_PKG}include/*.h)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PUBLIC ${DIR_PKG}include)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_exe_drv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_exe_drv(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"exe\")\n"
		    "set(TGT_OUT ${DIR_OUT_BIN})\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_sources(${PN}_${TN} PRIVATE $<TARGET_OBJECTS:_drv>)\n"
		    "target_include_directories(${PN}_${TN} PRIVATE $<TARGET_PROPERTY:_drv,INTERFACE_INCLUDE_DIRECTORIES>)\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE bin/\n"
		    ")\n"
		    "set(TN \"drv\")\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c ${DIR_PKG}include/*.h)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PUBLIC ${DIR_PKG}include)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_exe_transitive_drv)
{
	START;

	t_gen_common_t com = {0};
	fs_init(&com.fs, 2, 1, ALLOC_STD);
	proj_init(&com.proj, 1, 4, ALLOC_STD);

	uint pkg_id, exe_id, drv1_id, drv2_id, lib_id;
	target_t *target;

	proj_add_pkg(&com.proj, &pkg_id);
	target = proj_add_target(&com.proj, pkg_id, &exe_id);
	proj_set_str(&com.proj, target->strs + TGT_STR_NAME, STRV("exe"));
	target->type = TARGET_TYPE_EXE;

	target = proj_add_target(&com.proj, pkg_id, &drv1_id);
	proj_set_str(&com.proj, target->strs + TGT_STR_NAME, STRV("drv1"));
	target->type = TARGET_TYPE_DRV;

	target = proj_add_target(&com.proj, pkg_id, &drv2_id);
	proj_set_str(&com.proj, target->strs + TGT_STR_NAME, STRV("drv2"));
	target->type = TARGET_TYPE_DRV;

	target = proj_add_target(&com.proj, pkg_id, &lib_id);
	proj_set_str(&com.proj, target->strs + TGT_STR_NAME, STRV("lib"));
	target->type = TARGET_TYPE_LIB;

	proj_add_dep(&com.proj, exe_id, drv1_id);
	proj_add_dep(&com.proj, drv1_id, drv2_id);
	proj_add_dep(&com.proj, drv2_id, lib_id);

	gen_driver_t drv = t_gen_driver(STRV("C"));
	drv.fs		 = &com.fs;
	EXPECT_EQ(drv.gen(&drv, &com.proj, STRV_NULL, STRV_NULL), 0);

	char buf[8192] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"exe\")\n"
		    "set(TGT_OUT ${DIR_OUT_BIN})\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_link_libraries(${PN}_${TN} PRIVATE _lib)\n"
		    "target_sources(${PN}_${TN} PRIVATE $<TARGET_OBJECTS:_drv1> $<TARGET_OBJECTS:_drv2>)\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE bin/\n"
		    ")\n"
		    "set(TN \"drv1\")\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_link_libraries(${PN}_${TN} PUBLIC _drv2)\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n"
		    "set(TN \"drv2\")\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_link_libraries(${PN}_${TN} PUBLIC _lib)\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n"
		    "set(TN \"lib\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_exe_transitive_drv_oom)
{
	START;

	t_gen_common_t com = {0};
	fs_init(&com.fs, 2, 1, ALLOC_STD);
	proj_init(&com.proj, 1, 3, ALLOC_STD);

	uint pkg_id, exe_id, drv_id, lib_id;
	target_t *target;

	proj_add_pkg(&com.proj, &pkg_id);
	target = proj_add_target(&com.proj, pkg_id, &exe_id);
	proj_set_str(&com.proj, target->strs + TGT_STR_NAME, STRV("exe"));
	target->type = TARGET_TYPE_EXE;

	target = proj_add_target(&com.proj, pkg_id, &drv_id);
	proj_set_str(&com.proj, target->strs + TGT_STR_NAME, STRV("drv"));
	target->type = TARGET_TYPE_DRV;

	target = proj_add_target(&com.proj, pkg_id, &lib_id);
	proj_set_str(&com.proj, target->strs + TGT_STR_NAME, STRV("lib"));
	target->type = TARGET_TYPE_LIB;

	proj_add_dep(&com.proj, exe_id, drv_id);
	proj_add_dep(&com.proj, drv_id, lib_id);

	gen_driver_t drv  = t_gen_driver(STRV("C"));
	drv.fs		  = &com.fs;
	fail_after_t fail = {.fail = 6};

	drv.alloc = (alloc_t){
		.alloc	 = fail_after_alloc,
		.realloc = alloc_realloc_std,
		.free	 = alloc_free_std,
		.priv	 = &fail,
	};

	log_set_quiet(0, 1);
	EXPECT_EQ(drv.gen(&drv, &com.proj, STRV_NULL, STRV_NULL), 1);
	log_set_quiet(0, 0);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_lib(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}src/*.h ${DIR_PKG}src/*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"src/(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}src/${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY ${DIR_PROJ}bin/${ARCH}-Debug/lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG ${DIR_PROJ}bin/${ARCH}-Debug/lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE ${DIR_PROJ}bin/${ARCH}-Release/lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_lib_inc)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_lib_inc(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c ${DIR_PKG}include/*.h)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PUBLIC ${DIR_PKG}include)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_lib_src_inc)
{
	START;

	t_gen_common_t com = {0};

	fs_init(&com.fs, 2, 1, ALLOC_STD);

	proj_init(&com.proj, 1, 1, ALLOC_STD);

	uint pkg_id;
	target_t *target;

	proj_add_pkg(&com.proj, &pkg_id);
	target = proj_add_target(&com.proj, pkg_id, NULL);
	proj_set_str(&com.proj, target->strs + TGT_STR_SRC, STRV("src"));
	proj_set_str(&com.proj, target->strs + TGT_STR_INC, STRV("include"));
	target->type = TARGET_TYPE_LIB;

	gen_driver_t drv = t_gen_driver(STRV("C"));

	drv.fs = &com.fs;

	EXPECT_EQ(drv.gen(&drv, &com.proj, STRV_NULL, STRV_NULL), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}src/*.h ${DIR_PKG}src/*.c ${DIR_PKG}include/*.h)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"src/(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}src/${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PUBLIC ${DIR_PKG}include)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_lib_inc_priv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_lib_inc_priv(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PRIVATE ${DIR_PKG}src)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_lib_out)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_lib_out(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT libs)\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_lib_drv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_lib_drv(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"lib\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_link_libraries(${PN}_${TN} PUBLIC _drv)\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n"
		    "set(TN \"drv\")\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c ${DIR_PKG}include/*.h)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PUBLIC ${DIR_PKG}include)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_drv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_drv(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}drivers/*.h ${DIR_PKG}drivers/*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"drivers/(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}drivers/${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_drv_inc)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_drv_inc(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c ${DIR_PKG}include/*.h)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PUBLIC ${DIR_PKG}include)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_drv_inc_priv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_drv_inc_priv(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PRIVATE ${DIR_PKG}drivers)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_drv_out)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_drv_out(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT libs)\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_drv_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_drv_lib(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"lib\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c ${DIR_PKG}include/*.h)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PUBLIC ${DIR_PKG}include)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n"
		    "set(TN \"drv\")\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_link_libraries(${PN}_${TN} PUBLIC _lib)\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_test)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_test(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_TST})\n"
		    "set(DIR_OUT_TST_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}test/*.h ${DIR_PKG}test/*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"test/(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}test/${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "list(APPEND test_dependencies ${PN}_${TN})\n"
		    "string(APPEND cbuild_tests \"cbuild_add_test([=[${PN}_${TN}]=] [=[$<TARGET_FILE:${PN}_${TN}>]=])\\n\")\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE test/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_test_inc_priv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_test_inc_priv(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_TST})\n"
		    "set(DIR_OUT_TST_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PRIVATE ${DIR_PKG}test)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "list(APPEND test_dependencies ${PN}_${TN})\n"
		    "string(APPEND cbuild_tests \"cbuild_add_test([=[${PN}_${TN}]=] [=[$<TARGET_FILE:${PN}_${TN}>]=])\\n\")\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE test/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_test_out)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_test_out(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT tests)\n"
		    "set(DIR_OUT_TST_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "list(APPEND test_dependencies ${PN}_${TN})\n"
		    "string(APPEND cbuild_tests \"cbuild_add_test([=[${PN}_${TN}]=] [=[$<TARGET_FILE:${PN}_${TN}>]=])\\n\")\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE test/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_test_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_test_lib(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"lib\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c ${DIR_PKG}include/*.h)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PUBLIC ${DIR_PKG}include)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n"
		    "set(TN \"test\")\n"
		    "set(TGT_OUT ${DIR_OUT_TST})\n"
		    "set(DIR_OUT_TST_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_link_libraries(${PN}_${TN} PRIVATE _lib)\n"
		    "list(APPEND test_dependencies ${PN}_${TN})\n"
		    "string(APPEND cbuild_tests \"cbuild_add_test([=[${PN}_${TN}]=] [=[$<TARGET_FILE:${PN}_${TN}>]=])\\n\")\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE test/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_test_drv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_test_drv(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_TST})\n"
		    "set(DIR_OUT_TST_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_sources(${PN}_${TN} PRIVATE $<TARGET_OBJECTS:_>)\n"
		    "list(APPEND test_dependencies ${PN}_${TN})\n"
		    "string(APPEND cbuild_tests \"cbuild_add_test([=[${PN}_${TN}]=] [=[$<TARGET_FILE:${PN}_${TN}>]=])\\n\")\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE test/\n"
		    ")\n"
		    "set(TN \"\")\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_test_drv_inc)
{
	START;

	t_gen_common_t com = {0};
	fs_init(&com.fs, 2, 1, ALLOC_STD);
	proj_init(&com.proj, 1, 2, ALLOC_STD);

	uint pkg_id, tst_id, drv_id;
	target_t *target;

	proj_add_pkg(&com.proj, &pkg_id);
	target	     = proj_add_target(&com.proj, pkg_id, &tst_id);
	target->type = TARGET_TYPE_TST;
	target	     = proj_add_target(&com.proj, pkg_id, &drv_id);
	proj_set_str(&com.proj, target->strs + TGT_STR_INC, STRV("include"));
	target->type = TARGET_TYPE_DRV;

	proj_add_dep(&com.proj, tst_id, drv_id);

	gen_driver_t drv = t_gen_driver(STRV("C"));
	drv.fs		 = &com.fs;
	EXPECT_EQ(drv.gen(&drv, &com.proj, STRV_NULL, STRV_NULL), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_TST})\n"
		    "set(DIR_OUT_TST_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_sources(${PN}_${TN} PRIVATE $<TARGET_OBJECTS:_>)\n"
		    "target_include_directories(${PN}_${TN} PRIVATE $<TARGET_PROPERTY:_,INTERFACE_INCLUDE_DIRECTORIES>)\n"
		    "list(APPEND test_dependencies ${PN}_${TN})\n"
		    "string(APPEND cbuild_tests \"cbuild_add_test([=[${PN}_${TN}]=] [=[$<TARGET_FILE:${PN}_${TN}>]=])\\n\")\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG test/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE test/\n"
		    ")\n"
		    "set(TN \"\")\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c ${DIR_PKG}include/*.h)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} OBJECT ${${PN}_${TN}_src})\n"
		    "target_include_directories(${PN}_${TN} PUBLIC ${DIR_PKG}include)\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_multi)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_multi(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("./a/pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"a\")\n"
		    "set(${PN}_DIR \"a/\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_BIN})\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE bin/\n"
		    ")\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("./b/pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"b\")\n"
		    "set(${PN}_DIR \"b/\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_BIN})\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE bin/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_depends)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_depends(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("./lib/pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"lib\")\n"
		    "set(${PN}_DIR \"lib/\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("./exe/pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"exe\")\n"
		    "set(${PN}_DIR \"exe/\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_BIN})\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_link_libraries(${PN}_${TN} PRIVATE lib_)\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE bin/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_rdepends)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_rdepends(&com, STRV("C")), 0);

	char buf[2048] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("./base/pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"base\")\n"
		    "set(${PN}_DIR \"base/\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("./lib1/pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"lib1\")\n"
		    "set(${PN}_DIR \"lib1/\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_link_libraries(${PN}_${TN} PUBLIC base_)\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("./lib2/pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"lib2\")\n"
		    "set(${PN}_DIR \"lib2/\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_link_libraries(${PN}_${TN} PUBLIC base_)\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("./exe/pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"exe\")\n"
		    "set(${PN}_DIR \"exe/\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_OUT ${DIR_OUT_BIN})\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "target_link_libraries(${PN}_${TN} PRIVATE lib1_ lib2_)\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE bin/\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_ext_unknown)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_unknown(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT ${DIR_OUT_EXT})\n"
		    "set(TGT_PREP )\n"
		    "set(TGT_CONF )\n"
		    "set(TGT_COMP )\n"
		    "set(TGT_INST )\n"
		    "set(TGT_TGT )\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_ext_uri)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_uri(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(${PN}_URI url)\n"
		    "set(${PN}_URI_FILE file)\n"
		    "set(${PN}_URI_NAME name)\n"
		    "set(${PN}_URI_ROOT main/)\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(PKG_URI ${${PN}_URI})\n"
		    "set(PKG_URI_FILE ${${PN}_URI_FILE})\n"
		    "set(PKG_URI_NAME ${${PN}_URI_NAME})\n"
		    "set(PKG_URI_ROOT ${${PN}_URI_ROOT})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "set(DIR_TMP_EXT_PKG ${DIR_TMP_EXT}${PKG_DIR})\n"
		    "set(DIR_TMP_EXT_PKG_SRC ${DIR_TMP_EXT_PKG}${PKG_URI_NAME}-src/)\n"
		    "set(DIR_TMP_EXT_PKG_SRC_ROOT ${DIR_TMP_EXT_PKG_SRC}${PKG_URI_ROOT})\n"
		    "set(DIR_TMP_EXT_PKG_BUILD ${DIR_TMP_EXT_PKG}${PKG_URI_NAME}-build-${ARCH}-${CONFIG}/)\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT ${DIR_OUT_EXT})\n"
		    "set(TGT_PREP )\n"
		    "set(TGT_CONF )\n"
		    "set(TGT_COMP )\n"
		    "set(TGT_INST )\n"
		    "set(TGT_TGT )\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "if(NOT EXISTS ${DIR_TMP_DL}${PKG_URI_FILE})\n"
		    "\tfile(DOWNLOAD ${PKG_URI} ${DIR_TMP_DL}${PKG_URI_FILE}\n"
		    "\t\tSHOW_PROGRESS\n"
		    ")\n"
		    "endif()\n"
		    "file(ARCHIVE_EXTRACT INPUT \"${DIR_TMP_DL}${PKG_URI_FILE}\" DESTINATION \"${DIR_TMP_EXT_PKG_SRC}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_ext_cmd)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_cmd(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT ${DIR_OUT_EXT})\n"
		    "set(TGT_PREP prep)\n"
		    "set(TGT_CONF conf)\n"
		    "set(TGT_COMP comp)\n"
		    "set(TGT_INST inst)\n"
		    "set(TGT_TGT out)\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_ext_out)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_out(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT exts)\n"
		    "set(TGT_PREP )\n"
		    "set(TGT_CONF )\n"
		    "set(TGT_COMP )\n"
		    "set(TGT_INST )\n"
		    "set(TGT_TGT )\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_library(${PN}_${TN} STATIC IMPORTED)\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_ext_inc)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_inc(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT ${DIR_OUT_EXT})\n"
		    "set(TGT_PREP )\n"
		    "set(TGT_CONF )\n"
		    "set(TGT_COMP )\n"
		    "set(TGT_INST )\n"
		    "set(TGT_TGT )\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_library(${PN}_${TN} STATIC IMPORTED)\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tINTERFACE_INCLUDE_DIRECTORIES ${DIR_TMP_EXT_PKG_SRC_ROOT}include\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_ext_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_lib(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT ${DIR_OUT_EXT})\n"
		    "set(TGT_PREP )\n"
		    "set(TGT_CONF )\n"
		    "set(TGT_COMP )\n"
		    "set(TGT_INST )\n"
		    "set(TGT_TGT )\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_library(${PN}_${TN} STATIC IMPORTED)\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_ext_exe)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_exe(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT ${DIR_OUT_EXT})\n"
		    "set(TGT_PREP )\n"
		    "set(TGT_CONF )\n"
		    "set(TGT_COMP )\n"
		    "set(TGT_INST )\n"
		    "set(TGT_TGT )\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_executable(${PN}_${TN} IMPORTED)\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_ext_zip)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_zip(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(${PN}_URI url)\n"
		    "set(${PN}_URI_FILE file)\n"
		    "set(${PN}_URI_NAME name-1.0)\n"
		    "set(${PN}_URI_ROOT main/)\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(PKG_URI ${${PN}_URI})\n"
		    "set(PKG_URI_FILE ${${PN}_URI_FILE})\n"
		    "set(PKG_URI_NAME ${${PN}_URI_NAME})\n"
		    "set(PKG_URI_ROOT ${${PN}_URI_ROOT})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "set(DIR_TMP_EXT_PKG ${DIR_TMP_EXT}${PKG_DIR})\n"
		    "set(DIR_TMP_EXT_PKG_SRC ${DIR_TMP_EXT_PKG}${PKG_URI_NAME}-src/)\n"
		    "set(DIR_TMP_EXT_PKG_SRC_ROOT ${DIR_TMP_EXT_PKG_SRC}${PKG_URI_ROOT})\n"
		    "set(DIR_TMP_EXT_PKG_BUILD ${DIR_TMP_EXT_PKG}${PKG_URI_NAME}-build-${ARCH}-${CONFIG}/)\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT ${DIR_OUT_EXT})\n"
		    "set(TGT_PREP )\n"
		    "set(TGT_CONF )\n"
		    "set(TGT_COMP )\n"
		    "set(TGT_INST )\n"
		    "set(TGT_TGT )\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "if(NOT EXISTS ${DIR_TMP_DL}${PKG_URI_FILE})\n"
		    "\tfile(DOWNLOAD ${PKG_URI} ${DIR_TMP_DL}${PKG_URI_FILE}\n"
		    "\t\tSHOW_PROGRESS\n"
		    ")\n"
		    "endif()\n"
		    "file(ARCHIVE_EXTRACT INPUT \"${DIR_TMP_DL}${PKG_URI_FILE}\" DESTINATION \"${DIR_TMP_EXT_PKG_SRC}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_ext_tar)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_tar(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(${PN}_URI url)\n"
		    "set(${PN}_URI_FILE file)\n"
		    "set(${PN}_URI_NAME name-1.0)\n"
		    "set(${PN}_URI_ROOT main/)\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(PKG_URI ${${PN}_URI})\n"
		    "set(PKG_URI_FILE ${${PN}_URI_FILE})\n"
		    "set(PKG_URI_NAME ${${PN}_URI_NAME})\n"
		    "set(PKG_URI_ROOT ${${PN}_URI_ROOT})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "set(DIR_TMP_EXT_PKG ${DIR_TMP_EXT}${PKG_DIR})\n"
		    "set(DIR_TMP_EXT_PKG_SRC ${DIR_TMP_EXT_PKG}${PKG_URI_NAME}-src/)\n"
		    "set(DIR_TMP_EXT_PKG_SRC_ROOT ${DIR_TMP_EXT_PKG_SRC}${PKG_URI_ROOT})\n"
		    "set(DIR_TMP_EXT_PKG_BUILD ${DIR_TMP_EXT_PKG}${PKG_URI_NAME}-build-${ARCH}-${CONFIG}/)\n"
		    "\n"
		    "set(TN \"\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT ${DIR_OUT_EXT})\n"
		    "set(TGT_PREP )\n"
		    "set(TGT_CONF )\n"
		    "set(TGT_COMP )\n"
		    "set(TGT_INST )\n"
		    "set(TGT_TGT )\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "if(NOT EXISTS ${DIR_TMP_DL}${PKG_URI_FILE})\n"
		    "\tfile(DOWNLOAD ${PKG_URI} ${DIR_TMP_DL}${PKG_URI_FILE}\n"
		    "\t\tSHOW_PROGRESS\n"
		    ")\n"
		    "endif()\n"
		    "file(ARCHIVE_EXTRACT INPUT \"${DIR_TMP_DL}${PKG_URI_FILE}\" DESTINATION \"${DIR_TMP_EXT_PKG_SRC}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_ext_dep_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_dep_lib(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"lib\")\n"
		    "set(TGT_OUT ${DIR_OUT_LIB})\n"
		    "set(DIR_OUT_LIB_FILE ${TGT_OUT}${PN}${EXT_LIB})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_library(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_DEBUG lib/\n"
		    "\tARCHIVE_OUTPUT_DIRECTORY_RELEASE lib/\n"
		    "\tPREFIX \"\"\n"
		    ")\n"
		    "set(TN \"ext\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT ${DIR_OUT_EXT})\n"
		    "set(TGT_PREP )\n"
		    "set(TGT_CONF )\n"
		    "set(TGT_COMP )\n"
		    "set(TGT_INST )\n"
		    "set(TGT_TGT )\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "target_link_libraries(${PN}_${TN} INTERFACE _lib)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_cmake_pkg_ext_dep_exe)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_dep_exe(&com, STRV("C")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("pkg.cmake"), &tmp);
	EXPECT_STRN(tmp.data,
		    "set(PN \"\")\n"
		    "set(${PN}_DIR \"\")\n"
		    "set(DIR_OUT_EXT ${DIR_OUT}ext/${PN}/)\n"
		    "set(PKG_DIR ${${PN}_DIR})\n"
		    "set(DIR_PKG ${DIR_PROJ}${PKG_DIR})\n"
		    "\n"
		    "set(TN \"exe\")\n"
		    "set(TGT_OUT ${DIR_OUT_BIN})\n"
		    "set(DIR_OUT_BIN_FILE ${TGT_OUT}${PN}${EXT_EXE})\n"
		    "\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src ${DIR_PKG}*.h ${DIR_PKG}*.c)\n"
		    "list(FILTER ${PN}_${TN}_src EXCLUDE REGEX \"(windows|linux)/.*\\\\.c$\")\n"
		    "file(GLOB_RECURSE ${PN}_${TN}_src_platform ${DIR_PKG}${system}/*.c)\n"
		    "list(APPEND ${PN}_${TN}_src ${${PN}_${TN}_src_platform})\n"
		    "add_executable(${PN}_${TN} ${${PN}_${TN}_src})\n"
		    "if (CMAKE_C_COMPILER_ID MATCHES \"GNU|Clang\")\n"
		    "\ttarget_compile_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "\ttarget_link_options(${PN}_${TN} PRIVATE\n"
		    "\t\t$<$<CONFIG:Debug>:--coverage>\n"
		    "\t)\n"
		    "endif()\n"
		    "" EXPECTED_PRE_LINK ""
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_DEBUG bin/\n"
		    "\tRUNTIME_OUTPUT_DIRECTORY_RELEASE bin/\n"
		    ")\n"
		    "set(TN \"ext\")\n"
		    "set(TGT_SRC ${DIR_TMP_EXT_PKG_SRC_ROOT})\n"
		    "set(TGT_BUILD ${DIR_TMP_EXT_PKG_BUILD})\n"
		    "set(TGT_OUT ${DIR_OUT_EXT})\n"
		    "set(TGT_PREP )\n"
		    "set(TGT_CONF )\n"
		    "set(TGT_COMP )\n"
		    "set(TGT_INST )\n"
		    "set(TGT_TGT )\n"
		    "set(DIR_OUT_EXT_PKG ${TGT_OUT})\n"
		    "set(DIR_OUT_EXT_FILE ${DIR_OUT_EXT_PKG}${TGT_TGT})\n"
		    "\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" TGT_BUILD_DEBUG \"${TGT_BUILD}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" TGT_BUILD_RELEASE \"${TGT_BUILD}\")\n"
		    "file(MAKE_DIRECTORY \"${DIR_TMP_DL}\" \"${TGT_BUILD_DEBUG}\" \"${TGT_BUILD_RELEASE}\")\n"
		    "add_custom_target(${PN}_${TN}_build\n"
		    "\tALL\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -Dtarget=${PN}_${TN} -P \"${cbuild_progress_script}\"\n"
		    "\tCOMMAND ${TGT_PREP}\n"
		    "\tCOMMAND ${TGT_CONF}\n"
		    "\tCOMMAND ${TGT_COMP}\n"
		    "\tCOMMAND ${CMAKE_COMMAND} -E make_directory ${DIR_OUT_EXT_PKG}\n"
		    "\tCOMMAND ${TGT_INST}\n"
		    "\tWORKING_DIRECTORY ${TGT_BUILD}\n"
		    ")\n"
		    "add_dependencies(${PN}_${TN}_build _exe)\n"
		    "add_dependencies(${PN}_${TN} ${PN}_${TN}_build)\n"
		    "string(REPLACE \"$<CONFIG>\" \"Debug\" DIR_OUT_EXT_FILE_DEBUG \"${DIR_OUT_EXT_FILE}\")\n"
		    "string(REPLACE \"$<CONFIG>\" \"Release\" DIR_OUT_EXT_FILE_RELEASE \"${DIR_OUT_EXT_FILE}\")\n"
		    "set_target_properties(${PN}_${TN} PROPERTIES\n"
		    "\tIMPORTED_LOCATION ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_DEBUG ${DIR_OUT_EXT_FILE_DEBUG}\n"
		    "\tIMPORTED_LOCATION_RELEASE ${DIR_OUT_EXT_FILE_RELEASE}\n"
		    "\tOUTPUT_NAME \"${PN}\"\n"
		    ")\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

STEST(gen_cmake)
{
	SSTART;

	RUN(gen_cmake_null);
	RUN(gen_cmake_proj_build_dir);
	RUN(gen_cmake_proj_empty);
	RUN(gen_cmake_proj_name);
	RUN(gen_cmake_proj_unknown);
	RUN(gen_cmake_proj_exe);
	RUN(gen_cmake_proj_lib);
	RUN(gen_cmake_proj_local_lib);
	RUN(gen_cmake_proj_ext);
	RUN(gen_cmake_proj_test);
	RUN(gen_cmake_pkg);
	RUN(gen_cmake_pkg_exe);
	RUN(gen_cmake_pkg_exe_inc_priv);
	RUN(gen_cmake_pkg_exe_out);
	RUN(gen_cmake_pkg_exe_lib);
	RUN(gen_cmake_pkg_exe_drv);
	RUN(gen_cmake_pkg_exe_transitive_drv);
	RUN(gen_cmake_pkg_exe_transitive_drv_oom);
	RUN(gen_cmake_pkg_lib);
	RUN(gen_cmake_pkg_lib_inc);
	RUN(gen_cmake_pkg_lib_src_inc);
	RUN(gen_cmake_pkg_lib_inc_priv);
	RUN(gen_cmake_pkg_lib_out);
	RUN(gen_cmake_pkg_lib_drv);
	RUN(gen_cmake_pkg_drv);
	RUN(gen_cmake_pkg_drv_inc);
	RUN(gen_cmake_pkg_drv_inc_priv);
	RUN(gen_cmake_pkg_drv_out);
	RUN(gen_cmake_pkg_drv_lib);
	RUN(gen_cmake_pkg_test);
	RUN(gen_cmake_pkg_test_inc_priv);
	RUN(gen_cmake_pkg_test_out);
	RUN(gen_cmake_pkg_test_drv);
	RUN(gen_cmake_pkg_test_drv_inc);
	RUN(gen_cmake_pkg_test_lib);
	RUN(gen_cmake_pkg_multi);
	RUN(gen_cmake_pkg_depends);
	RUN(gen_cmake_pkg_rdepends);
	RUN(gen_cmake_pkg_ext_unknown);
	RUN(gen_cmake_pkg_ext_uri);
	RUN(gen_cmake_pkg_ext_cmd);
	RUN(gen_cmake_pkg_ext_out);
	RUN(gen_cmake_pkg_ext_inc);
	RUN(gen_cmake_pkg_ext_lib);
	RUN(gen_cmake_pkg_ext_exe);
	RUN(gen_cmake_pkg_ext_zip);
	RUN(gen_cmake_pkg_ext_tar);
	RUN(gen_cmake_pkg_ext_dep_lib);
	RUN(gen_cmake_pkg_ext_dep_exe);

	SEND;
}
