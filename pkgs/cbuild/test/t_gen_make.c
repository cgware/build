#include "t_gen_common.h"

#include "log.h"
#include "mem.h"
#include "path.h"
#include "test.h"

#define EXPECTED_BUILD_FLAGS                                                                                                               \
	"define _flags\n"                                                                                                                  \
	"$(DIR_OUT_INT).flags: FORCE\n"                                                                                                    \
	"\t@mkdir -p $$(@D)\n"                                                                                                             \
	"\t@printf '%s\\n' $(TCC_$(ARCH)) $(FLAGS_$(ARCH)) $(CFLAGS) $(CFLAGS_$(CONFIG)) $(CFLAGS_COV_$(CONFIG)) "                         \
	"$(LDFLAGS) $(LDFLAGS_$(CONFIG)) > $$@.tmp\n"                                                                                      \
	"\t@if cmp -s $$@.tmp $$@; then rm -f $$@.tmp; else mv $$@.tmp $$@; fi\n"                                                          \
	"\n"                                                                                                                               \
	"endef\n"                                                                                                                          \
	"\n"                                                                                                                               \
	"$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _flags,$(a),$(c)))))\n"                                           \
	"\n"

TEST(gen_make_null)
{
	START;

	gen_driver_t drv = *gen_find_param(STRV("M"));
	drv.alloc	 = ALLOC_STD;

	EXPECT_EQ(drv.gen(&drv, NULL, STRV_NULL, STRV_NULL), 1);

	END;
}

TEST(gen_make_init_oom)
{
	START;

	gen_driver_t drv = *gen_find_param(STRV("M"));
	drv.alloc	 = ALLOC_STD;
	proj_t proj	 = {0};
	mem_oom(1);
	EXPECT_EQ(drv.gen(&drv, &proj, STRV_NULL, STRV_NULL), 1);
	mem_oom(0);

	END;
}

TEST(gen_make_proj_build_dir)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_build_dir(&com, STRV("M")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("tmp/build/Makefile"), &tmp);
	EXPECT_STRN(tmp.data,
		    "ARCHS := host\n"
		    "CONFIGS := Debug\n"
		    "OPEN := 1\n"
		    "\n"
		    "BUILD_CONFIGS := $(CONFIGS) $(if $(filter cov cov_% %/cov,$(MAKECMDGOALS)),$(filter-out $(CONFIGS),Coverage))\n"
		    "\n"
		    "EXT_LIB := .a\n"
		    "EXT_EXE :=\n"
		    "\n"
		    "LCOV_IGNORE_UNUSED := $(shell lcov --version 2>/dev/null | awk '/version ([2-9]|[1-9][0-9])/ { printf \"%s\", "
		    "\"--ignore-errors unused\" }')\n"
		    "\n"
		    "CP := cp\n"
		    "DIR_PROJ := .." SEP ".." SEP "\n"
		    "DIR_BUILD :=\n"
		    "DIR_TMP := $(DIR_PROJ)tmp/\n"
		    "DIR_TMP_EXT := $(DIR_TMP)ext/\n"
		    "DIR_TMP_REP := $(DIR_TMP)report/\n"
		    "DIR_TMP_COV := $(DIR_TMP_REP)cov/\n"
		    "DIR_TMP_DL := $(DIR_TMP)dl/\n"
		    "DIR_OUT = $(DIR_PROJ)bin/$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT = $(DIR_OUT)int/\n"
		    "DIR_OUT_LIB = $(DIR_OUT)lib/\n"
		    "DIR_OUT_DRV = $(DIR_OUT)drivers/\n"
		    "DIR_OUT_BIN = $(DIR_OUT)bin/\n"
		    "ABS_DIR_OUT_BIN = $(abspath $(DIR_OUT_BIN))/\n"
		    "DIR_OUT_EXT = $(DIR_OUT)ext/$(PN)/\n"
		    "DIR_OUT_TST = $(DIR_OUT)test/\n"
		    "PKG_DIR = $($(PN)_DIR)\n"
		    "PKG_URI = $($(PN)_URI)\n"
		    "PKG_URI_FILE = $($(PN)_URI_FILE)\n"
		    "PKG_URI_NAME = $($(PN)_URI_NAME)\n"
		    "PKG_URI_ROOT = $($(PN)_URI_ROOT)\n"
		    "DIR_PKG = $(DIR_PROJ)$(PKG_DIR)\n"
		    "DIR_PKG_SRC = $(DIR_PKG)src/\n"
		    "DIR_PKG_INC = $(DIR_PKG)include/\n"
		    "DIR_PKG_DRV = $(DIR_PKG)drivers/\n"
		    "DIR_PKG_TST = $(DIR_PKG)test/\n"
		    "DIR_TMP_EXT_PKG = $(DIR_TMP_EXT)$(PKG_DIR)\n"
		    "DIR_TMP_EXT_PKG_SRC = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-src/\n"
		    "DIR_TMP_EXT_PKG_SRC_ROOT = $(DIR_TMP_EXT_PKG_SRC)$(PKG_URI_ROOT)\n"
		    "DIR_TMP_EXT_PKG_BUILD = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-build-$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT_SRC = $(DIR_OUT_INT)$(PN)/src/\n"
		    "DIR_OUT_INT_TST = $(DIR_OUT_INT)$(PN)/test/\n"
		    "DIR_OUT_DRV_PKG = $(DIR_OUT_DRV)$(PN)/\n"
		    "TGT_SRC = $($(PN)_$(TN)_SRC)\n"
		    "TGT_BUILD = $($(PN)_$(TN)_BUILD)\n"
		    "TGT_OUT = $($(PN)_$(TN)_OUT)\n"
		    "TGT_PREP = $($(PN)_$(TN)_PREP)\n"
		    "TGT_CONF = $($(PN)_$(TN)_CONF)\n"
		    "TGT_COMP = $($(PN)_$(TN)_COMP)\n"
		    "TGT_INST = $($(PN)_$(TN)_INST)\n"
		    "TGT_TGT = $($(PN)_$(TN)_TGT)\n"
		    "DIR_OUT_LIB_FILE = $(TGT_OUT)$(PN)$(EXT_LIB)\n"
		    "DIR_OUT_BIN_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_PKG = $(TGT_OUT)\n"
		    "DIR_OUT_TST_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_FILE = $(DIR_OUT_EXT_PKG)$(TGT_TGT)\n"
		    "\n"
		    "TCC_host := $(CC)\n"
		    "FLAGS_host :=\n"
		    "TCC_x64 := $(CC)\n"
		    "FLAGS_x64 := -m64\n"
		    "TCC_x86 := $(CC)\n"
		    "FLAGS_x86 := -m32\n"
		    "\n"
		    "CFLAGS := -Wall -Wextra -Werror -pedantic\n"
		    "CFLAGS_Debug := -O0 -ggdb\n"
		    "CFLAGS_Release :=\n"
		    "CFLAGS_Coverage := $(CFLAGS_Debug)\n"
		    "CFLAGS_COV_Coverage := -coverage\n"
		    "CFLAGS_ASan := -O1 -g -fno-omit-frame-pointer -fsanitize=address\n"
		    "CFLAGS_UBSan := -O1 -g -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=undefined\n"
		    "LDFLAGS :=\n"
		    "LDFLAGS_Debug :=\n"
		    "LDFLAGS_Release :=\n"
		    "LDFLAGS_Coverage := -coverage\n"
		    "LDFLAGS_ASan := -fsanitize=address\n"
		    "LDFLAGS_UBSan := -fsanitize=undefined\n"
		    "\n"
		    "PKGSRC_C = $(filter-out $(DIR_PKG_SRC)windows/%,$(shell find $(DIR_PKG_SRC) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGSRC_H = $(shell find $(DIR_PKG_SRC) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGDRV_C = $(filter-out $(DIR_PKG_DRV)windows/%,$(shell find $(DIR_PKG_DRV) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGDRV_H = $(shell find $(DIR_PKG_DRV) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGTST_C = $(filter-out $(DIR_PKG_TST)windows/%,$(shell find $(DIR_PKG_TST) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGTST_H = $(shell find $(DIR_PKG_TST) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGINC_H = $(shell find $(DIR_PKG_INC) -type f -name '*.h' 2>/dev/null)\n"
		    "\n"
		    "PKGSRC_OBJ = $(patsubst $(DIR_PKG_SRC)%.c,$(DIR_OUT_INT_SRC)%.o,$(PKGSRC_C))\n"
		    "PKGSRC_GCDA = $(patsubst %.o,%.gcda,$(PKGSRC_OBJ))\n"
		    "PKGDRV_OBJ = $(patsubst $(DIR_PKG_DRV)%.c,$(DIR_OUT_DRV_PKG)%.o,$(PKGDRV_C))\n"
		    "PKGDRV_GCDA = $(patsubst %.o,%.gcda,$(PKGDRV_OBJ))\n"
		    "PKGTST_OBJ = $(patsubst $(DIR_PKG_TST)%.c,$(DIR_OUT_INT_TST)%.o,$(PKGTST_C))\n"
		    "PKGTST_GCDA = $(patsubst %.o,%.gcda,$(PKGTST_OBJ))\n"
		    "\n"
		    "ARCH = $1\n"
		    "CONFIG = $2\n"
		    "\n"
		    ".PHONY: all test cov FORCE\n"
		    "\n"
		    "all:\n"
		    "\n"
		    "" EXPECTED_BUILD_FLAGS "",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_proj_empty)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_empty(&com, STRV("M")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("Makefile"), &tmp);
	EXPECT_STRN(tmp.data,
		    "ARCHS := host\n"
		    "CONFIGS := Debug\n"
		    "OPEN := 1\n"
		    "\n"
		    "BUILD_CONFIGS := $(CONFIGS) $(if $(filter cov cov_% %/cov,$(MAKECMDGOALS)),$(filter-out $(CONFIGS),Coverage))\n"
		    "\n"
		    "EXT_LIB := .a\n"
		    "EXT_EXE :=\n"
		    "\n"
		    "LCOV_IGNORE_UNUSED := $(shell lcov --version 2>/dev/null | awk '/version ([2-9]|[1-9][0-9])/ { printf \"%s\", "
		    "\"--ignore-errors unused\" }')\n"
		    "\n"
		    "CP := cp\n"
		    "DIR_PROJ :=\n"
		    "DIR_BUILD :=\n"
		    "DIR_TMP := $(DIR_PROJ)tmp/\n"
		    "DIR_TMP_EXT := $(DIR_TMP)ext/\n"
		    "DIR_TMP_REP := $(DIR_TMP)report/\n"
		    "DIR_TMP_COV := $(DIR_TMP_REP)cov/\n"
		    "DIR_TMP_DL := $(DIR_TMP)dl/\n"
		    "DIR_OUT = $(DIR_PROJ)bin/$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT = $(DIR_OUT)int/\n"
		    "DIR_OUT_LIB = $(DIR_OUT)lib/\n"
		    "DIR_OUT_DRV = $(DIR_OUT)drivers/\n"
		    "DIR_OUT_BIN = $(DIR_OUT)bin/\n"
		    "ABS_DIR_OUT_BIN = $(abspath $(DIR_OUT_BIN))/\n"
		    "DIR_OUT_EXT = $(DIR_OUT)ext/$(PN)/\n"
		    "DIR_OUT_TST = $(DIR_OUT)test/\n"
		    "PKG_DIR = $($(PN)_DIR)\n"
		    "PKG_URI = $($(PN)_URI)\n"
		    "PKG_URI_FILE = $($(PN)_URI_FILE)\n"
		    "PKG_URI_NAME = $($(PN)_URI_NAME)\n"
		    "PKG_URI_ROOT = $($(PN)_URI_ROOT)\n"
		    "DIR_PKG = $(DIR_PROJ)$(PKG_DIR)\n"
		    "DIR_PKG_SRC = $(DIR_PKG)src/\n"
		    "DIR_PKG_INC = $(DIR_PKG)include/\n"
		    "DIR_PKG_DRV = $(DIR_PKG)drivers/\n"
		    "DIR_PKG_TST = $(DIR_PKG)test/\n"
		    "DIR_TMP_EXT_PKG = $(DIR_TMP_EXT)$(PKG_DIR)\n"
		    "DIR_TMP_EXT_PKG_SRC = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-src/\n"
		    "DIR_TMP_EXT_PKG_SRC_ROOT = $(DIR_TMP_EXT_PKG_SRC)$(PKG_URI_ROOT)\n"
		    "DIR_TMP_EXT_PKG_BUILD = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-build-$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT_SRC = $(DIR_OUT_INT)$(PN)/src/\n"
		    "DIR_OUT_INT_TST = $(DIR_OUT_INT)$(PN)/test/\n"
		    "DIR_OUT_DRV_PKG = $(DIR_OUT_DRV)$(PN)/\n"
		    "TGT_SRC = $($(PN)_$(TN)_SRC)\n"
		    "TGT_BUILD = $($(PN)_$(TN)_BUILD)\n"
		    "TGT_OUT = $($(PN)_$(TN)_OUT)\n"
		    "TGT_PREP = $($(PN)_$(TN)_PREP)\n"
		    "TGT_CONF = $($(PN)_$(TN)_CONF)\n"
		    "TGT_COMP = $($(PN)_$(TN)_COMP)\n"
		    "TGT_INST = $($(PN)_$(TN)_INST)\n"
		    "TGT_TGT = $($(PN)_$(TN)_TGT)\n"
		    "DIR_OUT_LIB_FILE = $(TGT_OUT)$(PN)$(EXT_LIB)\n"
		    "DIR_OUT_BIN_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_PKG = $(TGT_OUT)\n"
		    "DIR_OUT_TST_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_FILE = $(DIR_OUT_EXT_PKG)$(TGT_TGT)\n"
		    "\n"
		    "TCC_host := $(CC)\n"
		    "FLAGS_host :=\n"
		    "TCC_x64 := $(CC)\n"
		    "FLAGS_x64 := -m64\n"
		    "TCC_x86 := $(CC)\n"
		    "FLAGS_x86 := -m32\n"
		    "\n"
		    "CFLAGS := -Wall -Wextra -Werror -pedantic\n"
		    "CFLAGS_Debug := -O0 -ggdb\n"
		    "CFLAGS_Release :=\n"
		    "CFLAGS_Coverage := $(CFLAGS_Debug)\n"
		    "CFLAGS_COV_Coverage := -coverage\n"
		    "CFLAGS_ASan := -O1 -g -fno-omit-frame-pointer -fsanitize=address\n"
		    "CFLAGS_UBSan := -O1 -g -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=undefined\n"
		    "LDFLAGS :=\n"
		    "LDFLAGS_Debug :=\n"
		    "LDFLAGS_Release :=\n"
		    "LDFLAGS_Coverage := -coverage\n"
		    "LDFLAGS_ASan := -fsanitize=address\n"
		    "LDFLAGS_UBSan := -fsanitize=undefined\n"
		    "\n"
		    "PKGSRC_C = $(filter-out $(DIR_PKG_SRC)windows/%,$(shell find $(DIR_PKG_SRC) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGSRC_H = $(shell find $(DIR_PKG_SRC) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGDRV_C = $(filter-out $(DIR_PKG_DRV)windows/%,$(shell find $(DIR_PKG_DRV) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGDRV_H = $(shell find $(DIR_PKG_DRV) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGTST_C = $(filter-out $(DIR_PKG_TST)windows/%,$(shell find $(DIR_PKG_TST) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGTST_H = $(shell find $(DIR_PKG_TST) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGINC_H = $(shell find $(DIR_PKG_INC) -type f -name '*.h' 2>/dev/null)\n"
		    "\n"
		    "PKGSRC_OBJ = $(patsubst $(DIR_PKG_SRC)%.c,$(DIR_OUT_INT_SRC)%.o,$(PKGSRC_C))\n"
		    "PKGSRC_GCDA = $(patsubst %.o,%.gcda,$(PKGSRC_OBJ))\n"
		    "PKGDRV_OBJ = $(patsubst $(DIR_PKG_DRV)%.c,$(DIR_OUT_DRV_PKG)%.o,$(PKGDRV_C))\n"
		    "PKGDRV_GCDA = $(patsubst %.o,%.gcda,$(PKGDRV_OBJ))\n"
		    "PKGTST_OBJ = $(patsubst $(DIR_PKG_TST)%.c,$(DIR_OUT_INT_TST)%.o,$(PKGTST_C))\n"
		    "PKGTST_GCDA = $(patsubst %.o,%.gcda,$(PKGTST_OBJ))\n"
		    "\n"
		    "ARCH = $1\n"
		    "CONFIG = $2\n"
		    "\n"
		    ".PHONY: all test cov FORCE\n"
		    "\n"
		    "all:\n"
		    "\n"
		    "" EXPECTED_BUILD_FLAGS "",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_proj_name)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_name(&com, STRV("M")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("Makefile"), &tmp);
	EXPECT_STRN(tmp.data,
		    "ARCHS := host\n"
		    "CONFIGS := Debug\n"
		    "OPEN := 1\n"
		    "\n"
		    "BUILD_CONFIGS := $(CONFIGS) $(if $(filter cov cov_% %/cov,$(MAKECMDGOALS)),$(filter-out $(CONFIGS),Coverage))\n"
		    "\n"
		    "EXT_LIB := .a\n"
		    "EXT_EXE :=\n"
		    "\n"
		    "LCOV_IGNORE_UNUSED := $(shell lcov --version 2>/dev/null | awk '/version ([2-9]|[1-9][0-9])/ { printf \"%s\", "
		    "\"--ignore-errors unused\" }')\n"
		    "\n"
		    "CP := cp\n"
		    "DIR_PROJ :=\n"
		    "DIR_BUILD :=\n"
		    "DIR_TMP := $(DIR_PROJ)tmp/\n"
		    "DIR_TMP_EXT := $(DIR_TMP)ext/\n"
		    "DIR_TMP_REP := $(DIR_TMP)report/\n"
		    "DIR_TMP_COV := $(DIR_TMP_REP)cov/\n"
		    "DIR_TMP_DL := $(DIR_TMP)dl/\n"
		    "DIR_OUT = $(DIR_PROJ)bin/$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT = $(DIR_OUT)int/\n"
		    "DIR_OUT_LIB = $(DIR_OUT)lib/\n"
		    "DIR_OUT_DRV = $(DIR_OUT)drivers/\n"
		    "DIR_OUT_BIN = $(DIR_OUT)bin/\n"
		    "ABS_DIR_OUT_BIN = $(abspath $(DIR_OUT_BIN))/\n"
		    "DIR_OUT_EXT = $(DIR_OUT)ext/$(PN)/\n"
		    "DIR_OUT_TST = $(DIR_OUT)test/\n"
		    "PKG_DIR = $($(PN)_DIR)\n"
		    "PKG_URI = $($(PN)_URI)\n"
		    "PKG_URI_FILE = $($(PN)_URI_FILE)\n"
		    "PKG_URI_NAME = $($(PN)_URI_NAME)\n"
		    "PKG_URI_ROOT = $($(PN)_URI_ROOT)\n"
		    "DIR_PKG = $(DIR_PROJ)$(PKG_DIR)\n"
		    "DIR_PKG_SRC = $(DIR_PKG)src/\n"
		    "DIR_PKG_INC = $(DIR_PKG)include/\n"
		    "DIR_PKG_DRV = $(DIR_PKG)drivers/\n"
		    "DIR_PKG_TST = $(DIR_PKG)test/\n"
		    "DIR_TMP_EXT_PKG = $(DIR_TMP_EXT)$(PKG_DIR)\n"
		    "DIR_TMP_EXT_PKG_SRC = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-src/\n"
		    "DIR_TMP_EXT_PKG_SRC_ROOT = $(DIR_TMP_EXT_PKG_SRC)$(PKG_URI_ROOT)\n"
		    "DIR_TMP_EXT_PKG_BUILD = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-build-$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT_SRC = $(DIR_OUT_INT)$(PN)/src/\n"
		    "DIR_OUT_INT_TST = $(DIR_OUT_INT)$(PN)/test/\n"
		    "DIR_OUT_DRV_PKG = $(DIR_OUT_DRV)$(PN)/\n"
		    "TGT_SRC = $($(PN)_$(TN)_SRC)\n"
		    "TGT_BUILD = $($(PN)_$(TN)_BUILD)\n"
		    "TGT_OUT = $($(PN)_$(TN)_OUT)\n"
		    "TGT_PREP = $($(PN)_$(TN)_PREP)\n"
		    "TGT_CONF = $($(PN)_$(TN)_CONF)\n"
		    "TGT_COMP = $($(PN)_$(TN)_COMP)\n"
		    "TGT_INST = $($(PN)_$(TN)_INST)\n"
		    "TGT_TGT = $($(PN)_$(TN)_TGT)\n"
		    "DIR_OUT_LIB_FILE = $(TGT_OUT)$(PN)$(EXT_LIB)\n"
		    "DIR_OUT_BIN_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_PKG = $(TGT_OUT)\n"
		    "DIR_OUT_TST_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_FILE = $(DIR_OUT_EXT_PKG)$(TGT_TGT)\n"
		    "\n"
		    "TCC_host := $(CC)\n"
		    "FLAGS_host :=\n"
		    "TCC_x64 := $(CC)\n"
		    "FLAGS_x64 := -m64\n"
		    "TCC_x86 := $(CC)\n"
		    "FLAGS_x86 := -m32\n"
		    "\n"
		    "CFLAGS := -Wall -Wextra -Werror -pedantic\n"
		    "CFLAGS_Debug := -O0 -ggdb\n"
		    "CFLAGS_Release :=\n"
		    "CFLAGS_Coverage := $(CFLAGS_Debug)\n"
		    "CFLAGS_COV_Coverage := -coverage\n"
		    "CFLAGS_ASan := -O1 -g -fno-omit-frame-pointer -fsanitize=address\n"
		    "CFLAGS_UBSan := -O1 -g -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=undefined\n"
		    "LDFLAGS :=\n"
		    "LDFLAGS_Debug :=\n"
		    "LDFLAGS_Release :=\n"
		    "LDFLAGS_Coverage := -coverage\n"
		    "LDFLAGS_ASan := -fsanitize=address\n"
		    "LDFLAGS_UBSan := -fsanitize=undefined\n"
		    "\n"
		    "PKGSRC_C = $(filter-out $(DIR_PKG_SRC)windows/%,$(shell find $(DIR_PKG_SRC) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGSRC_H = $(shell find $(DIR_PKG_SRC) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGDRV_C = $(filter-out $(DIR_PKG_DRV)windows/%,$(shell find $(DIR_PKG_DRV) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGDRV_H = $(shell find $(DIR_PKG_DRV) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGTST_C = $(filter-out $(DIR_PKG_TST)windows/%,$(shell find $(DIR_PKG_TST) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGTST_H = $(shell find $(DIR_PKG_TST) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGINC_H = $(shell find $(DIR_PKG_INC) -type f -name '*.h' 2>/dev/null)\n"
		    "\n"
		    "PKGSRC_OBJ = $(patsubst $(DIR_PKG_SRC)%.c,$(DIR_OUT_INT_SRC)%.o,$(PKGSRC_C))\n"
		    "PKGSRC_GCDA = $(patsubst %.o,%.gcda,$(PKGSRC_OBJ))\n"
		    "PKGDRV_OBJ = $(patsubst $(DIR_PKG_DRV)%.c,$(DIR_OUT_DRV_PKG)%.o,$(PKGDRV_C))\n"
		    "PKGDRV_GCDA = $(patsubst %.o,%.gcda,$(PKGDRV_OBJ))\n"
		    "PKGTST_OBJ = $(patsubst $(DIR_PKG_TST)%.c,$(DIR_OUT_INT_TST)%.o,$(PKGTST_C))\n"
		    "PKGTST_GCDA = $(patsubst %.o,%.gcda,$(PKGTST_OBJ))\n"
		    "\n"
		    "ARCH = $1\n"
		    "CONFIG = $2\n"
		    "\n"
		    ".PHONY: all test cov FORCE\n"
		    "\n"
		    "all:\n"
		    "\n"
		    "" EXPECTED_BUILD_FLAGS "",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_proj_unknown)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_unknown(&com, STRV("M")), 0);

	char buf[4096] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("Makefile"), &tmp);
	EXPECT_STRN(tmp.data,
		    "ARCHS := host\n"
		    "CONFIGS := Debug\n"
		    "OPEN := 1\n"
		    "\n"
		    "BUILD_CONFIGS := $(CONFIGS) $(if $(filter cov cov_% %/cov,$(MAKECMDGOALS)),$(filter-out $(CONFIGS),Coverage))\n"
		    "\n"
		    "EXT_LIB := .a\n"
		    "EXT_EXE :=\n"
		    "\n"
		    "LCOV_IGNORE_UNUSED := $(shell lcov --version 2>/dev/null | awk '/version ([2-9]|[1-9][0-9])/ { printf \"%s\", "
		    "\"--ignore-errors unused\" }')\n"
		    "\n"
		    "CP := cp\n"
		    "DIR_PROJ :=\n"
		    "DIR_BUILD :=\n"
		    "DIR_TMP := $(DIR_PROJ)tmp/\n"
		    "DIR_TMP_EXT := $(DIR_TMP)ext/\n"
		    "DIR_TMP_REP := $(DIR_TMP)report/\n"
		    "DIR_TMP_COV := $(DIR_TMP_REP)cov/\n"
		    "DIR_TMP_DL := $(DIR_TMP)dl/\n"
		    "DIR_OUT = $(DIR_PROJ)bin/$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT = $(DIR_OUT)int/\n"
		    "DIR_OUT_LIB = $(DIR_OUT)lib/\n"
		    "DIR_OUT_DRV = $(DIR_OUT)drivers/\n"
		    "DIR_OUT_BIN = $(DIR_OUT)bin/\n"
		    "ABS_DIR_OUT_BIN = $(abspath $(DIR_OUT_BIN))/\n"
		    "DIR_OUT_EXT = $(DIR_OUT)ext/$(PN)/\n"
		    "DIR_OUT_TST = $(DIR_OUT)test/\n"
		    "PKG_DIR = $($(PN)_DIR)\n"
		    "PKG_URI = $($(PN)_URI)\n"
		    "PKG_URI_FILE = $($(PN)_URI_FILE)\n"
		    "PKG_URI_NAME = $($(PN)_URI_NAME)\n"
		    "PKG_URI_ROOT = $($(PN)_URI_ROOT)\n"
		    "DIR_PKG = $(DIR_PROJ)$(PKG_DIR)\n"
		    "DIR_PKG_SRC = $(DIR_PKG)src/\n"
		    "DIR_PKG_INC = $(DIR_PKG)include/\n"
		    "DIR_PKG_DRV = $(DIR_PKG)drivers/\n"
		    "DIR_PKG_TST = $(DIR_PKG)test/\n"
		    "DIR_TMP_EXT_PKG = $(DIR_TMP_EXT)$(PKG_DIR)\n"
		    "DIR_TMP_EXT_PKG_SRC = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-src/\n"
		    "DIR_TMP_EXT_PKG_SRC_ROOT = $(DIR_TMP_EXT_PKG_SRC)$(PKG_URI_ROOT)\n"
		    "DIR_TMP_EXT_PKG_BUILD = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-build-$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT_SRC = $(DIR_OUT_INT)$(PN)/src/\n"
		    "DIR_OUT_INT_TST = $(DIR_OUT_INT)$(PN)/test/\n"
		    "DIR_OUT_DRV_PKG = $(DIR_OUT_DRV)$(PN)/\n"
		    "TGT_SRC = $($(PN)_$(TN)_SRC)\n"
		    "TGT_BUILD = $($(PN)_$(TN)_BUILD)\n"
		    "TGT_OUT = $($(PN)_$(TN)_OUT)\n"
		    "TGT_PREP = $($(PN)_$(TN)_PREP)\n"
		    "TGT_CONF = $($(PN)_$(TN)_CONF)\n"
		    "TGT_COMP = $($(PN)_$(TN)_COMP)\n"
		    "TGT_INST = $($(PN)_$(TN)_INST)\n"
		    "TGT_TGT = $($(PN)_$(TN)_TGT)\n"
		    "DIR_OUT_LIB_FILE = $(TGT_OUT)$(PN)$(EXT_LIB)\n"
		    "DIR_OUT_BIN_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_PKG = $(TGT_OUT)\n"
		    "DIR_OUT_TST_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_FILE = $(DIR_OUT_EXT_PKG)$(TGT_TGT)\n"
		    "\n"
		    "TCC_host := $(CC)\n"
		    "FLAGS_host :=\n"
		    "TCC_x64 := $(CC)\n"
		    "FLAGS_x64 := -m64\n"
		    "TCC_x86 := $(CC)\n"
		    "FLAGS_x86 := -m32\n"
		    "\n"
		    "CFLAGS := -Wall -Wextra -Werror -pedantic\n"
		    "CFLAGS_Debug := -O0 -ggdb\n"
		    "CFLAGS_Release :=\n"
		    "CFLAGS_Coverage := $(CFLAGS_Debug)\n"
		    "CFLAGS_COV_Coverage := -coverage\n"
		    "CFLAGS_ASan := -O1 -g -fno-omit-frame-pointer -fsanitize=address\n"
		    "CFLAGS_UBSan := -O1 -g -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=undefined\n"
		    "LDFLAGS :=\n"
		    "LDFLAGS_Debug :=\n"
		    "LDFLAGS_Release :=\n"
		    "LDFLAGS_Coverage := -coverage\n"
		    "LDFLAGS_ASan := -fsanitize=address\n"
		    "LDFLAGS_UBSan := -fsanitize=undefined\n"
		    "\n"
		    "PKGSRC_C = $(filter-out $(DIR_PKG_SRC)windows/%,$(shell find $(DIR_PKG_SRC) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGSRC_H = $(shell find $(DIR_PKG_SRC) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGDRV_C = $(filter-out $(DIR_PKG_DRV)windows/%,$(shell find $(DIR_PKG_DRV) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGDRV_H = $(shell find $(DIR_PKG_DRV) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGTST_C = $(filter-out $(DIR_PKG_TST)windows/%,$(shell find $(DIR_PKG_TST) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGTST_H = $(shell find $(DIR_PKG_TST) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGINC_H = $(shell find $(DIR_PKG_INC) -type f -name '*.h' 2>/dev/null)\n"
		    "\n"
		    "PKGSRC_OBJ = $(patsubst $(DIR_PKG_SRC)%.c,$(DIR_OUT_INT_SRC)%.o,$(PKGSRC_C))\n"
		    "PKGSRC_GCDA = $(patsubst %.o,%.gcda,$(PKGSRC_OBJ))\n"
		    "PKGDRV_OBJ = $(patsubst $(DIR_PKG_DRV)%.c,$(DIR_OUT_DRV_PKG)%.o,$(PKGDRV_C))\n"
		    "PKGDRV_GCDA = $(patsubst %.o,%.gcda,$(PKGDRV_OBJ))\n"
		    "PKGTST_OBJ = $(patsubst $(DIR_PKG_TST)%.c,$(DIR_OUT_INT_TST)%.o,$(PKGTST_C))\n"
		    "PKGTST_GCDA = $(patsubst %.o,%.gcda,$(PKGTST_OBJ))\n"
		    "\n"
		    "ARCH = $1\n"
		    "CONFIG = $2\n"
		    "\n"
		    ".PHONY: all test cov FORCE\n"
		    "\n"
		    "all:\n"
		    "\n"
		    "" EXPECTED_BUILD_FLAGS ""
		    "ifeq ($(CBUILD_PROGRESS),1)\n"
		    "cbuild_progress = $(if $(cbuild_seen_$1),,$(eval cbuild_seen_$1 := 1)$(info CBUILD_TARGET $1))\n"
		    "endif\n"
		    "\n"
		    "include $(DIR_BUILD)pkg.mk\n"
		    "\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("pkg.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := pkg\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_proj_exe)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_exe(&com, STRV("M")), 0);

	char buf[6144] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("Makefile"), &tmp);
	EXPECT_STRN(tmp.data,
		    "ARCHS := host\n"
		    "CONFIGS := Debug\n"
		    "OPEN := 1\n"
		    "\n"
		    "BUILD_CONFIGS := $(CONFIGS) $(if $(filter cov cov_% %/cov,$(MAKECMDGOALS)),$(filter-out $(CONFIGS),Coverage))\n"
		    "\n"
		    "EXT_LIB := .a\n"
		    "EXT_EXE :=\n"
		    "\n"
		    "LCOV_IGNORE_UNUSED := $(shell lcov --version 2>/dev/null | awk '/version ([2-9]|[1-9][0-9])/ { printf \"%s\", "
		    "\"--ignore-errors unused\" }')\n"
		    "\n"
		    "CP := cp\n"
		    "DIR_PROJ :=\n"
		    "DIR_BUILD :=\n"
		    "DIR_TMP := $(DIR_PROJ)tmp/\n"
		    "DIR_TMP_EXT := $(DIR_TMP)ext/\n"
		    "DIR_TMP_REP := $(DIR_TMP)report/\n"
		    "DIR_TMP_COV := $(DIR_TMP_REP)cov/\n"
		    "DIR_TMP_DL := $(DIR_TMP)dl/\n"
		    "DIR_OUT = $(DIR_PROJ)bin/$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT = $(DIR_OUT)int/\n"
		    "DIR_OUT_LIB = $(DIR_OUT)lib/\n"
		    "DIR_OUT_DRV = $(DIR_OUT)drivers/\n"
		    "DIR_OUT_BIN = $(DIR_OUT)bin/\n"
		    "ABS_DIR_OUT_BIN = $(abspath $(DIR_OUT_BIN))/\n"
		    "DIR_OUT_EXT = $(DIR_OUT)ext/$(PN)/\n"
		    "DIR_OUT_TST = $(DIR_OUT)test/\n"
		    "PKG_DIR = $($(PN)_DIR)\n"
		    "PKG_URI = $($(PN)_URI)\n"
		    "PKG_URI_FILE = $($(PN)_URI_FILE)\n"
		    "PKG_URI_NAME = $($(PN)_URI_NAME)\n"
		    "PKG_URI_ROOT = $($(PN)_URI_ROOT)\n"
		    "DIR_PKG = $(DIR_PROJ)$(PKG_DIR)\n"
		    "DIR_PKG_SRC = $(DIR_PKG)src/\n"
		    "DIR_PKG_INC = $(DIR_PKG)include/\n"
		    "DIR_PKG_DRV = $(DIR_PKG)drivers/\n"
		    "DIR_PKG_TST = $(DIR_PKG)test/\n"
		    "DIR_TMP_EXT_PKG = $(DIR_TMP_EXT)$(PKG_DIR)\n"
		    "DIR_TMP_EXT_PKG_SRC = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-src/\n"
		    "DIR_TMP_EXT_PKG_SRC_ROOT = $(DIR_TMP_EXT_PKG_SRC)$(PKG_URI_ROOT)\n"
		    "DIR_TMP_EXT_PKG_BUILD = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-build-$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT_SRC = $(DIR_OUT_INT)$(PN)/src/\n"
		    "DIR_OUT_INT_TST = $(DIR_OUT_INT)$(PN)/test/\n"
		    "DIR_OUT_DRV_PKG = $(DIR_OUT_DRV)$(PN)/\n"
		    "TGT_SRC = $($(PN)_$(TN)_SRC)\n"
		    "TGT_BUILD = $($(PN)_$(TN)_BUILD)\n"
		    "TGT_OUT = $($(PN)_$(TN)_OUT)\n"
		    "TGT_PREP = $($(PN)_$(TN)_PREP)\n"
		    "TGT_CONF = $($(PN)_$(TN)_CONF)\n"
		    "TGT_COMP = $($(PN)_$(TN)_COMP)\n"
		    "TGT_INST = $($(PN)_$(TN)_INST)\n"
		    "TGT_TGT = $($(PN)_$(TN)_TGT)\n"
		    "DIR_OUT_LIB_FILE = $(TGT_OUT)$(PN)$(EXT_LIB)\n"
		    "DIR_OUT_BIN_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_PKG = $(TGT_OUT)\n"
		    "DIR_OUT_TST_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_FILE = $(DIR_OUT_EXT_PKG)$(TGT_TGT)\n"
		    "\n"
		    "TCC_host := $(CC)\n"
		    "FLAGS_host :=\n"
		    "TCC_x64 := $(CC)\n"
		    "FLAGS_x64 := -m64\n"
		    "TCC_x86 := $(CC)\n"
		    "FLAGS_x86 := -m32\n"
		    "\n"
		    "CFLAGS := -Wall -Wextra -Werror -pedantic\n"
		    "CFLAGS_Debug := -O0 -ggdb\n"
		    "CFLAGS_Release :=\n"
		    "CFLAGS_Coverage := $(CFLAGS_Debug)\n"
		    "CFLAGS_COV_Coverage := -coverage\n"
		    "CFLAGS_ASan := -O1 -g -fno-omit-frame-pointer -fsanitize=address\n"
		    "CFLAGS_UBSan := -O1 -g -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=undefined\n"
		    "LDFLAGS :=\n"
		    "LDFLAGS_Debug :=\n"
		    "LDFLAGS_Release :=\n"
		    "LDFLAGS_Coverage := -coverage\n"
		    "LDFLAGS_ASan := -fsanitize=address\n"
		    "LDFLAGS_UBSan := -fsanitize=undefined\n"
		    "\n"
		    "PKGSRC_C = $(filter-out $(DIR_PKG_SRC)windows/%,$(shell find $(DIR_PKG_SRC) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGSRC_H = $(shell find $(DIR_PKG_SRC) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGDRV_C = $(filter-out $(DIR_PKG_DRV)windows/%,$(shell find $(DIR_PKG_DRV) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGDRV_H = $(shell find $(DIR_PKG_DRV) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGTST_C = $(filter-out $(DIR_PKG_TST)windows/%,$(shell find $(DIR_PKG_TST) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGTST_H = $(shell find $(DIR_PKG_TST) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGINC_H = $(shell find $(DIR_PKG_INC) -type f -name '*.h' 2>/dev/null)\n"
		    "\n"
		    "PKGSRC_OBJ = $(patsubst $(DIR_PKG_SRC)%.c,$(DIR_OUT_INT_SRC)%.o,$(PKGSRC_C))\n"
		    "PKGSRC_GCDA = $(patsubst %.o,%.gcda,$(PKGSRC_OBJ))\n"
		    "PKGDRV_OBJ = $(patsubst $(DIR_PKG_DRV)%.c,$(DIR_OUT_DRV_PKG)%.o,$(PKGDRV_C))\n"
		    "PKGDRV_GCDA = $(patsubst %.o,%.gcda,$(PKGDRV_OBJ))\n"
		    "PKGTST_OBJ = $(patsubst $(DIR_PKG_TST)%.c,$(DIR_OUT_INT_TST)%.o,$(PKGTST_C))\n"
		    "PKGTST_GCDA = $(patsubst %.o,%.gcda,$(PKGTST_OBJ))\n"
		    "\n",
		    3491);
	EXPECT_STRN(tmp.data + 3491,
		    "ARCH = $1\n"
		    "CONFIG = $2\n"
		    "\n"
		    ".PHONY: all test cov FORCE\n"
		    "\n"
		    "all:\n"
		    "\n"
		    "" EXPECTED_BUILD_FLAGS ""
		    "define _exe\n"
		    "$(PN)_$(TN)_$(ARCH)_$(CONFIG) := $(DIR_OUT_BIN_FILE)\n"
		    "\n"
		    "all: $(if $(filter $(CONFIG),$(CONFIGS)),$(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile)\n"
		    "\n"
		    ".PHONY: $(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile\n"
		    "\n"
		    "$(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile: $(DIR_OUT_BIN_FILE)\n"
		    "\n"
		    "$(DIR_OUT_BIN_FILE): $($(PN)_$(TN)_DRIVERS:%=$(DIR_OUT_DRV)%) $(PKGSRC_OBJ) "
		    "$($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG)))\n"
		    "\t$$(call cbuild_progress,$(PN)_$(TN))\n"
		    "\t@mkdir -pv $$(@D)\n"
		    "\t$(TCC_$(ARCH)) $(FLAGS_$(ARCH)) $(LDFLAGS) $(LDFLAGS_$(CONFIG)) -o $$@ $(PKGSRC_OBJ) "
		    "$($(PN)_$(TN)_DRIVERS:%=$(DIR_OUT_DRV)%) "
		    "$($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG)))\n"
		    "\n"
		    "$(DIR_OUT_INT_SRC)%.o: $(DIR_PKG_SRC)%.c $(PKGSRC_H) $($(PN)_$(TN)_HEADERS) "
		    "$($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG))) $(DIR_OUT_INT).flags\n"
		    "\t$$(call cbuild_progress,$(PN)_$(TN))\n"
		    "\t@mkdir -pv $$(@D)\n"
		    "\t$(TCC_$(ARCH)) $(FLAGS_$(ARCH)) -c $(DIR_PKG_SRC:%=-I%) $($(PN)_$(TN)_INCLUDE_PRIV:%=-I%) "
		    "$($(PN)_$(TN)_INCLUDE:%=-I%) $(CFLAGS) $(CFLAGS_$(CONFIG)) $(CFLAGS_COV_$(CONFIG)) -o $$@ $$<\n"
		    "\t@$(if $(CFLAGS_COV_$(CONFIG)),rm -f \"$$(@:.o=.gcda)\")\n"
		    "\n"
		    "endef\n"
		    "\n"
		    "define exe\n"
		    "$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _exe,$(a),$(c)))))\n"
		    "endef\n"
		    "\n"
		    "ifeq ($(CBUILD_PROGRESS),1)\n"
		    "cbuild_progress = $(if $(cbuild_seen_$1),,$(eval cbuild_seen_$1 := 1)$(info CBUILD_TARGET $1))\n"
		    "endif\n"
		    "\n"
		    "include $(DIR_BUILD)pkg.mk\n"
		    "\n",
		    tmp.len - 3491);

	fs_reads(&com.fs, STRV("pkg.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := pkg\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_BIN)\n"
		    "$(eval $(call exe))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_proj_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_lib(&com, STRV("M")), 0);

	char buf[6144] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("Makefile"), &tmp);
	EXPECT_STRN(tmp.data,
		    "ARCHS := host\n"
		    "CONFIGS := Debug\n"
		    "OPEN := 1\n"
		    "\n"
		    "BUILD_CONFIGS := $(CONFIGS) $(if $(filter cov cov_% %/cov,$(MAKECMDGOALS)),$(filter-out $(CONFIGS),Coverage))\n"
		    "\n"
		    "EXT_LIB := .a\n"
		    "EXT_EXE :=\n"
		    "\n"
		    "LCOV_IGNORE_UNUSED := $(shell lcov --version 2>/dev/null | awk '/version ([2-9]|[1-9][0-9])/ { printf \"%s\", "
		    "\"--ignore-errors unused\" }')\n"
		    "\n"
		    "CP := cp\n"
		    "DIR_PROJ :=\n"
		    "DIR_BUILD :=\n"
		    "DIR_TMP := $(DIR_PROJ)tmp/\n"
		    "DIR_TMP_EXT := $(DIR_TMP)ext/\n"
		    "DIR_TMP_REP := $(DIR_TMP)report/\n"
		    "DIR_TMP_COV := $(DIR_TMP_REP)cov/\n"
		    "DIR_TMP_DL := $(DIR_TMP)dl/\n"
		    "DIR_OUT = $(DIR_PROJ)bin/$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT = $(DIR_OUT)int/\n"
		    "DIR_OUT_LIB = $(DIR_OUT)lib/\n"
		    "DIR_OUT_DRV = $(DIR_OUT)drivers/\n"
		    "DIR_OUT_BIN = $(DIR_OUT)bin/\n"
		    "ABS_DIR_OUT_BIN = $(abspath $(DIR_OUT_BIN))/\n"
		    "DIR_OUT_EXT = $(DIR_OUT)ext/$(PN)/\n"
		    "DIR_OUT_TST = $(DIR_OUT)test/\n"
		    "PKG_DIR = $($(PN)_DIR)\n"
		    "PKG_URI = $($(PN)_URI)\n"
		    "PKG_URI_FILE = $($(PN)_URI_FILE)\n"
		    "PKG_URI_NAME = $($(PN)_URI_NAME)\n"
		    "PKG_URI_ROOT = $($(PN)_URI_ROOT)\n"
		    "DIR_PKG = $(DIR_PROJ)$(PKG_DIR)\n"
		    "DIR_PKG_SRC = $(DIR_PKG)src/\n"
		    "DIR_PKG_INC = $(DIR_PKG)include/\n"
		    "DIR_PKG_DRV = $(DIR_PKG)drivers/\n"
		    "DIR_PKG_TST = $(DIR_PKG)test/\n"
		    "DIR_TMP_EXT_PKG = $(DIR_TMP_EXT)$(PKG_DIR)\n"
		    "DIR_TMP_EXT_PKG_SRC = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-src/\n"
		    "DIR_TMP_EXT_PKG_SRC_ROOT = $(DIR_TMP_EXT_PKG_SRC)$(PKG_URI_ROOT)\n"
		    "DIR_TMP_EXT_PKG_BUILD = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-build-$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT_SRC = $(DIR_OUT_INT)$(PN)/src/\n"
		    "DIR_OUT_INT_TST = $(DIR_OUT_INT)$(PN)/test/\n"
		    "DIR_OUT_DRV_PKG = $(DIR_OUT_DRV)$(PN)/\n"
		    "TGT_SRC = $($(PN)_$(TN)_SRC)\n"
		    "TGT_BUILD = $($(PN)_$(TN)_BUILD)\n"
		    "TGT_OUT = $($(PN)_$(TN)_OUT)\n"
		    "TGT_PREP = $($(PN)_$(TN)_PREP)\n"
		    "TGT_CONF = $($(PN)_$(TN)_CONF)\n"
		    "TGT_COMP = $($(PN)_$(TN)_COMP)\n"
		    "TGT_INST = $($(PN)_$(TN)_INST)\n"
		    "TGT_TGT = $($(PN)_$(TN)_TGT)\n"
		    "DIR_OUT_LIB_FILE = $(TGT_OUT)$(PN)$(EXT_LIB)\n"
		    "DIR_OUT_BIN_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_PKG = $(TGT_OUT)\n"
		    "DIR_OUT_TST_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_FILE = $(DIR_OUT_EXT_PKG)$(TGT_TGT)\n"
		    "\n"
		    "TCC_host := $(CC)\n"
		    "FLAGS_host :=\n"
		    "TCC_x64 := $(CC)\n"
		    "FLAGS_x64 := -m64\n"
		    "TCC_x86 := $(CC)\n"
		    "FLAGS_x86 := -m32\n"
		    "\n"
		    "CFLAGS := -Wall -Wextra -Werror -pedantic\n"
		    "CFLAGS_Debug := -O0 -ggdb\n"
		    "CFLAGS_Release :=\n"
		    "CFLAGS_Coverage := $(CFLAGS_Debug)\n"
		    "CFLAGS_COV_Coverage := -coverage\n"
		    "CFLAGS_ASan := -O1 -g -fno-omit-frame-pointer -fsanitize=address\n"
		    "CFLAGS_UBSan := -O1 -g -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=undefined\n"
		    "LDFLAGS :=\n"
		    "LDFLAGS_Debug :=\n"
		    "LDFLAGS_Release :=\n"
		    "LDFLAGS_Coverage := -coverage\n"
		    "LDFLAGS_ASan := -fsanitize=address\n"
		    "LDFLAGS_UBSan := -fsanitize=undefined\n"
		    "\n"
		    "PKGSRC_C = $(filter-out $(DIR_PKG_SRC)windows/%,$(shell find $(DIR_PKG_SRC) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGSRC_H = $(shell find $(DIR_PKG_SRC) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGDRV_C = $(filter-out $(DIR_PKG_DRV)windows/%,$(shell find $(DIR_PKG_DRV) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGDRV_H = $(shell find $(DIR_PKG_DRV) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGTST_C = $(filter-out $(DIR_PKG_TST)windows/%,$(shell find $(DIR_PKG_TST) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGTST_H = $(shell find $(DIR_PKG_TST) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGINC_H = $(shell find $(DIR_PKG_INC) -type f -name '*.h' 2>/dev/null)\n"
		    "\n"
		    "PKGSRC_OBJ = $(patsubst $(DIR_PKG_SRC)%.c,$(DIR_OUT_INT_SRC)%.o,$(PKGSRC_C))\n"
		    "PKGSRC_GCDA = $(patsubst %.o,%.gcda,$(PKGSRC_OBJ))\n"
		    "PKGDRV_OBJ = $(patsubst $(DIR_PKG_DRV)%.c,$(DIR_OUT_DRV_PKG)%.o,$(PKGDRV_C))\n"
		    "PKGDRV_GCDA = $(patsubst %.o,%.gcda,$(PKGDRV_OBJ))\n"
		    "PKGTST_OBJ = $(patsubst $(DIR_PKG_TST)%.c,$(DIR_OUT_INT_TST)%.o,$(PKGTST_C))\n"
		    "PKGTST_GCDA = $(patsubst %.o,%.gcda,$(PKGTST_OBJ))\n"
		    "\n",
		    3491);

	EXPECT_STRN(tmp.data + 3491,
		    "ARCH = $1\n"
		    "CONFIG = $2\n"
		    "\n"
		    ".PHONY: all test cov FORCE\n"
		    "\n"
		    "all:\n"
		    "\n"
		    "" EXPECTED_BUILD_FLAGS ""
		    "define _lib\n"
		    "$(PN)_$(TN)_$(ARCH)_$(CONFIG) := $(DIR_OUT_LIB_FILE)\n"
		    "\n"
		    "GCDA_$(ARCH)_$(CONFIG) += $(PKGSRC_GCDA)\n"
		    "\n"
		    "all: $(if $(filter $(CONFIG),$(CONFIGS)),$(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile)\n"
		    "\n"
		    ".PHONY: $(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile\n"
		    "\n"
		    "$(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile: $(DIR_OUT_LIB_FILE)\n"
		    "\n"
		    "$(DIR_OUT_LIB_FILE): $(PKGSRC_OBJ)\n"
		    "\t$$(call cbuild_progress,$(PN)_$(TN))\n"
		    "\t@mkdir -pv $$(@D)\n"
		    "\tar rcs $$@ $(PKGSRC_OBJ)\n"
		    "\n"
		    "$(DIR_OUT_INT_SRC)%.o: $(DIR_PKG_SRC)%.c $(PKGSRC_H) $($(PN)_$(TN)_HEADERS) "
		    "$($(PN)_$(TN)_LIBS:%=$$(%_$(ARCH)_$(CONFIG))) $(DIR_OUT_INT).flags\n"
		    "\t$$(call cbuild_progress,$(PN)_$(TN))\n"
		    "\t@mkdir -pv $$(@D)\n"
		    "\t$(TCC_$(ARCH)) $(FLAGS_$(ARCH)) -c $(DIR_PKG_SRC:%=-I%) $($(PN)_$(TN)_INCLUDE_PRIV:%=-I%) "
		    "$($(PN)_$(TN)_INCLUDE:%=-I%) $(CFLAGS) $(CFLAGS_$(CONFIG)) $(CFLAGS_COV_$(CONFIG)) -o $$@ $$<\n"
		    "\t@$(if $(CFLAGS_COV_$(CONFIG)),rm -f \"$$(@:.o=.gcda)\")\n"
		    "\n"
		    "endef\n"
		    "\n"
		    "define lib\n"
		    "$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _lib,$(a),$(c)))))\n"
		    "endef\n"
		    "\n"
		    "ifeq ($(CBUILD_PROGRESS),1)\n"
		    "cbuild_progress = $(if $(cbuild_seen_$1),,$(eval cbuild_seen_$1 := 1)$(info CBUILD_TARGET $1))\n"
		    "endif\n"
		    "\n"
		    "include $(DIR_BUILD)pkg.mk\n"
		    "\n",
		    tmp.len - 3491);

	fs_reads(&com.fs, STRV("pkg.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := pkg\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(eval $(call lib))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_proj_local_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_local_lib(&com, STRV("M")), 0);
	str_t out = strz(256);
	EXPECT_EQ(fs_reads(&com.fs, STRV("build/Makefile"), &out), 0);
	EXPECT_NOT_NULL(strv_find(STRVS(out), STRV("DIR_PKG = $(or $($(PN)_SOURCE_DIR),$(DIR_PROJ)$(PKG_DIR))\n")));
	EXPECT_EQ(fs_reads(&com.fs, STRV("build/local/math/math.mk"), &out), 0);
	EXPECT_NOT_NULL(strv_find(STRVS(out), STRV("$(PN)_SOURCE_DIR := /external/math/\n")));

	str_free(&out);
	t_gen_free(&com);
	END;
}

TEST(gen_make_proj_ext)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_ext(&com, STRV("M")), 0);

	char buf[6144] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("Makefile"), &tmp);
	EXPECT_STRN(tmp.data,
		    "ARCHS := host\n"
		    "CONFIGS := Debug\n"
		    "OPEN := 1\n"
		    "\n"
		    "BUILD_CONFIGS := $(CONFIGS) $(if $(filter cov cov_% %/cov,$(MAKECMDGOALS)),$(filter-out $(CONFIGS),Coverage))\n"
		    "\n"
		    "EXT_LIB := .a\n"
		    "EXT_EXE :=\n"
		    "\n"
		    "LCOV_IGNORE_UNUSED := $(shell lcov --version 2>/dev/null | awk '/version ([2-9]|[1-9][0-9])/ { printf \"%s\", "
		    "\"--ignore-errors unused\" }')\n"
		    "\n"
		    "CP := cp\n"
		    "DIR_PROJ :=\n"
		    "DIR_BUILD :=\n"
		    "DIR_TMP := $(DIR_PROJ)tmp/\n"
		    "DIR_TMP_EXT := $(DIR_TMP)ext/\n"
		    "DIR_TMP_REP := $(DIR_TMP)report/\n"
		    "DIR_TMP_COV := $(DIR_TMP_REP)cov/\n"
		    "DIR_TMP_DL := $(DIR_TMP)dl/\n"
		    "DIR_OUT = $(DIR_PROJ)bin/$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT = $(DIR_OUT)int/\n"
		    "DIR_OUT_LIB = $(DIR_OUT)lib/\n"
		    "DIR_OUT_DRV = $(DIR_OUT)drivers/\n"
		    "DIR_OUT_BIN = $(DIR_OUT)bin/\n"
		    "ABS_DIR_OUT_BIN = $(abspath $(DIR_OUT_BIN))/\n"
		    "DIR_OUT_EXT = $(DIR_OUT)ext/$(PN)/\n"
		    "DIR_OUT_TST = $(DIR_OUT)test/\n"
		    "PKG_DIR = $($(PN)_DIR)\n"
		    "PKG_URI = $($(PN)_URI)\n"
		    "PKG_URI_FILE = $($(PN)_URI_FILE)\n"
		    "PKG_URI_NAME = $($(PN)_URI_NAME)\n"
		    "PKG_URI_ROOT = $($(PN)_URI_ROOT)\n"
		    "DIR_PKG = $(DIR_PROJ)$(PKG_DIR)\n"
		    "DIR_PKG_SRC = $(DIR_PKG)src/\n"
		    "DIR_PKG_INC = $(DIR_PKG)include/\n"
		    "DIR_PKG_DRV = $(DIR_PKG)drivers/\n"
		    "DIR_PKG_TST = $(DIR_PKG)test/\n"
		    "DIR_TMP_EXT_PKG = $(DIR_TMP_EXT)$(PKG_DIR)\n"
		    "DIR_TMP_EXT_PKG_SRC = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-src/\n"
		    "DIR_TMP_EXT_PKG_SRC_ROOT = $(DIR_TMP_EXT_PKG_SRC)$(PKG_URI_ROOT)\n"
		    "DIR_TMP_EXT_PKG_BUILD = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-build-$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT_SRC = $(DIR_OUT_INT)$(PN)/src/\n"
		    "DIR_OUT_INT_TST = $(DIR_OUT_INT)$(PN)/test/\n"
		    "DIR_OUT_DRV_PKG = $(DIR_OUT_DRV)$(PN)/\n"
		    "TGT_SRC = $($(PN)_$(TN)_SRC)\n"
		    "TGT_BUILD = $($(PN)_$(TN)_BUILD)\n"
		    "TGT_OUT = $($(PN)_$(TN)_OUT)\n"
		    "TGT_PREP = $($(PN)_$(TN)_PREP)\n"
		    "TGT_CONF = $($(PN)_$(TN)_CONF)\n"
		    "TGT_COMP = $($(PN)_$(TN)_COMP)\n"
		    "TGT_INST = $($(PN)_$(TN)_INST)\n"
		    "TGT_TGT = $($(PN)_$(TN)_TGT)\n"
		    "DIR_OUT_LIB_FILE = $(TGT_OUT)$(PN)$(EXT_LIB)\n"
		    "DIR_OUT_BIN_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_PKG = $(TGT_OUT)\n"
		    "DIR_OUT_TST_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_FILE = $(DIR_OUT_EXT_PKG)$(TGT_TGT)\n"
		    "\n"
		    "TCC_host := $(CC)\n"
		    "FLAGS_host :=\n"
		    "TCC_x64 := $(CC)\n"
		    "FLAGS_x64 := -m64\n"
		    "TCC_x86 := $(CC)\n"
		    "FLAGS_x86 := -m32\n"
		    "\n"
		    "CFLAGS := -Wall -Wextra -Werror -pedantic\n"
		    "CFLAGS_Debug := -O0 -ggdb\n"
		    "CFLAGS_Release :=\n"
		    "CFLAGS_Coverage := $(CFLAGS_Debug)\n"
		    "CFLAGS_COV_Coverage := -coverage\n"
		    "CFLAGS_ASan := -O1 -g -fno-omit-frame-pointer -fsanitize=address\n"
		    "CFLAGS_UBSan := -O1 -g -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=undefined\n"
		    "LDFLAGS :=\n"
		    "LDFLAGS_Debug :=\n"
		    "LDFLAGS_Release :=\n"
		    "LDFLAGS_Coverage := -coverage\n"
		    "LDFLAGS_ASan := -fsanitize=address\n"
		    "LDFLAGS_UBSan := -fsanitize=undefined\n"
		    "\n"
		    "PKGSRC_C = $(filter-out $(DIR_PKG_SRC)windows/%,$(shell find $(DIR_PKG_SRC) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGSRC_H = $(shell find $(DIR_PKG_SRC) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGDRV_C = $(filter-out $(DIR_PKG_DRV)windows/%,$(shell find $(DIR_PKG_DRV) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGDRV_H = $(shell find $(DIR_PKG_DRV) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGTST_C = $(filter-out $(DIR_PKG_TST)windows/%,$(shell find $(DIR_PKG_TST) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGTST_H = $(shell find $(DIR_PKG_TST) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGINC_H = $(shell find $(DIR_PKG_INC) -type f -name '*.h' 2>/dev/null)\n"
		    "\n"
		    "PKGSRC_OBJ = $(patsubst $(DIR_PKG_SRC)%.c,$(DIR_OUT_INT_SRC)%.o,$(PKGSRC_C))\n"
		    "PKGSRC_GCDA = $(patsubst %.o,%.gcda,$(PKGSRC_OBJ))\n"
		    "PKGDRV_OBJ = $(patsubst $(DIR_PKG_DRV)%.c,$(DIR_OUT_DRV_PKG)%.o,$(PKGDRV_C))\n"
		    "PKGDRV_GCDA = $(patsubst %.o,%.gcda,$(PKGDRV_OBJ))\n"
		    "PKGTST_OBJ = $(patsubst $(DIR_PKG_TST)%.c,$(DIR_OUT_INT_TST)%.o,$(PKGTST_C))\n"
		    "PKGTST_GCDA = $(patsubst %.o,%.gcda,$(PKGTST_OBJ))\n"
		    "\n",
		    3491);

	EXPECT_STRN(tmp.data + 3491,
		    "ARCH = $1\n"
		    "CONFIG = $2\n"
		    "\n"
		    ".PHONY: all test cov FORCE\n"
		    "\n"
		    "all:\n"
		    "\n"
		    "" EXPECTED_BUILD_FLAGS ""
		    "define fetch_wget\n"
		    "$(DIR_TMP_DL)$(PKG_URI_FILE):\n"
		    "\t@mkdir -pv $$(@D)\n"
		    "\twget $(PKG_URI) -O $$@\n"
		    "\n"
		    "endef\n"
		    "\n"
		    "define ext_zip\n"
		    "$(DIR_TMP_EXT_PKG_SRC): $(DIR_TMP_DL)$(PKG_URI_FILE)\n"
		    "\t@mkdir -pv $$(@D)\n"
		    "\tunzip $$< -d $$@\n"
		    "\n"
		    "endef\n"
		    "\n"
		    "define _ext\n"
		    "$(PN)_$(TN)_$(ARCH)_$(CONFIG) := $(DIR_OUT_EXT_FILE)\n"
		    "\n"
		    "all: $(if $(filter $(CONFIG),$(CONFIGS)),$(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile)\n"
		    "\n"
		    ".PHONY: $(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile\n"
		    "\n"
		    "$(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile: $(DIR_OUT_EXT_FILE)\n"
		    "\n"
		    "$(DIR_OUT_EXT_FILE): $(DIR_TMP_EXT_PKG_SRC)\n"
		    "\t$$(call cbuild_progress,$(PN)_$(TN))\n"
		    "\t@mkdir -pv $$(@D) $(DIR_TMP_EXT_PKG_BUILD)\n"
		    "\tcd $(TGT_BUILD) && $(if $(strip $(TGT_PREP)),$(TGT_PREP),:)\n"
		    "\tcd $(TGT_BUILD) && $(if $(strip $(TGT_CONF)),$(TGT_CONF),:)\n"
		    "\tcd $(TGT_BUILD) && $(if $(strip $(TGT_COMP)),$(TGT_COMP),:)\n"
		    "\tcd $(TGT_BUILD) && $(if $(strip $(TGT_INST)),$(TGT_INST),:)\n"
		    "\n"
		    "endef\n"
		    "\n"
		    "define ext\n"
		    "$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _ext,$(a),$(c)))))\n"
		    "endef\n"
		    "\n"
		    "ifeq ($(CBUILD_PROGRESS),1)\n"
		    "cbuild_progress = $(if $(cbuild_seen_$1),,$(eval cbuild_seen_$1 := 1)$(info CBUILD_TARGET $1))\n"
		    "endif\n"
		    "\n"
		    "include $(DIR_BUILD)pkg.mk\n"
		    "\n",
		    tmp.len - 3491);

	fs_reads(&com.fs, STRV("pkg.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "$(PN)_URI := url\n"
		    "$(PN)_URI_FILE := \n"
		    "$(PN)_URI_NAME := \n"
		    "$(eval $(call fetch_wget))\n"
		    "$(eval $(call ext_zip))\n"
		    "TN := pkg\n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath $(DIR_OUT_EXT))/\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_proj_test)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_proj_test(&com, STRV("M")), 0);

	char buf[7680] = {0};
	str_t tmp      = STRB(buf, 0);

	fs_reads(&com.fs, STRV("Makefile"), &tmp);
	EXPECT_STRN(tmp.data,
		    "ARCHS := host\n"
		    "CONFIGS := Debug\n"
		    "OPEN := 1\n"
		    "\n"
		    "BUILD_CONFIGS := $(CONFIGS) $(if $(filter cov cov_% %/cov,$(MAKECMDGOALS)),$(filter-out $(CONFIGS),Coverage))\n"
		    "\n"
		    "EXT_LIB := .a\n"
		    "EXT_EXE :=\n"
		    "\n"
		    "LCOV_IGNORE_UNUSED := $(shell lcov --version 2>/dev/null | awk '/version ([2-9]|[1-9][0-9])/ { printf \"%s\", "
		    "\"--ignore-errors unused\" }')\n"
		    "\n"
		    "CP := cp\n"
		    "DIR_PROJ :=\n"
		    "DIR_BUILD :=\n"
		    "DIR_TMP := $(DIR_PROJ)tmp/\n"
		    "DIR_TMP_EXT := $(DIR_TMP)ext/\n"
		    "DIR_TMP_REP := $(DIR_TMP)report/\n"
		    "DIR_TMP_COV := $(DIR_TMP_REP)cov/\n"
		    "DIR_TMP_DL := $(DIR_TMP)dl/\n"
		    "DIR_OUT = $(DIR_PROJ)bin/$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT = $(DIR_OUT)int/\n"
		    "DIR_OUT_LIB = $(DIR_OUT)lib/\n"
		    "DIR_OUT_DRV = $(DIR_OUT)drivers/\n"
		    "DIR_OUT_BIN = $(DIR_OUT)bin/\n"
		    "ABS_DIR_OUT_BIN = $(abspath $(DIR_OUT_BIN))/\n"
		    "DIR_OUT_EXT = $(DIR_OUT)ext/$(PN)/\n"
		    "DIR_OUT_TST = $(DIR_OUT)test/\n"
		    "PKG_DIR = $($(PN)_DIR)\n"
		    "PKG_URI = $($(PN)_URI)\n"
		    "PKG_URI_FILE = $($(PN)_URI_FILE)\n"
		    "PKG_URI_NAME = $($(PN)_URI_NAME)\n"
		    "PKG_URI_ROOT = $($(PN)_URI_ROOT)\n"
		    "DIR_PKG = $(DIR_PROJ)$(PKG_DIR)\n"
		    "DIR_PKG_SRC = $(DIR_PKG)src/\n"
		    "DIR_PKG_INC = $(DIR_PKG)include/\n"
		    "DIR_PKG_DRV = $(DIR_PKG)drivers/\n"
		    "DIR_PKG_TST = $(DIR_PKG)test/\n"
		    "DIR_TMP_EXT_PKG = $(DIR_TMP_EXT)$(PKG_DIR)\n"
		    "DIR_TMP_EXT_PKG_SRC = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-src/\n"
		    "DIR_TMP_EXT_PKG_SRC_ROOT = $(DIR_TMP_EXT_PKG_SRC)$(PKG_URI_ROOT)\n"
		    "DIR_TMP_EXT_PKG_BUILD = $(DIR_TMP_EXT_PKG)$(PKG_URI_NAME)-build-$(ARCH)-$(CONFIG)/\n"
		    "DIR_OUT_INT_SRC = $(DIR_OUT_INT)$(PN)/src/\n"
		    "DIR_OUT_INT_TST = $(DIR_OUT_INT)$(PN)/test/\n"
		    "DIR_OUT_DRV_PKG = $(DIR_OUT_DRV)$(PN)/\n"
		    "TGT_SRC = $($(PN)_$(TN)_SRC)\n"
		    "TGT_BUILD = $($(PN)_$(TN)_BUILD)\n"
		    "TGT_OUT = $($(PN)_$(TN)_OUT)\n"
		    "TGT_PREP = $($(PN)_$(TN)_PREP)\n"
		    "TGT_CONF = $($(PN)_$(TN)_CONF)\n"
		    "TGT_COMP = $($(PN)_$(TN)_COMP)\n"
		    "TGT_INST = $($(PN)_$(TN)_INST)\n"
		    "TGT_TGT = $($(PN)_$(TN)_TGT)\n"
		    "DIR_OUT_LIB_FILE = $(TGT_OUT)$(PN)$(EXT_LIB)\n"
		    "DIR_OUT_BIN_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_PKG = $(TGT_OUT)\n"
		    "DIR_OUT_TST_FILE = $(TGT_OUT)$(PN)$(EXT_EXE)\n"
		    "DIR_OUT_EXT_FILE = $(DIR_OUT_EXT_PKG)$(TGT_TGT)\n"
		    "\n"
		    "TCC_host := $(CC)\n"
		    "FLAGS_host :=\n"
		    "TCC_x64 := $(CC)\n"
		    "FLAGS_x64 := -m64\n"
		    "TCC_x86 := $(CC)\n"
		    "FLAGS_x86 := -m32\n"
		    "\n"
		    "CFLAGS := -Wall -Wextra -Werror -pedantic\n"
		    "CFLAGS_Debug := -O0 -ggdb\n"
		    "CFLAGS_Release :=\n"
		    "CFLAGS_Coverage := $(CFLAGS_Debug)\n"
		    "CFLAGS_COV_Coverage := -coverage\n"
		    "CFLAGS_ASan := -O1 -g -fno-omit-frame-pointer -fsanitize=address\n"
		    "CFLAGS_UBSan := -O1 -g -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=undefined\n"
		    "LDFLAGS :=\n"
		    "LDFLAGS_Debug :=\n"
		    "LDFLAGS_Release :=\n"
		    "LDFLAGS_Coverage := -coverage\n"
		    "LDFLAGS_ASan := -fsanitize=address\n"
		    "LDFLAGS_UBSan := -fsanitize=undefined\n"
		    "\n"
		    "PKGSRC_C = $(filter-out $(DIR_PKG_SRC)windows/%,$(shell find $(DIR_PKG_SRC) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGSRC_H = $(shell find $(DIR_PKG_SRC) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGDRV_C = $(filter-out $(DIR_PKG_DRV)windows/%,$(shell find $(DIR_PKG_DRV) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGDRV_H = $(shell find $(DIR_PKG_DRV) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGTST_C = $(filter-out $(DIR_PKG_TST)windows/%,$(shell find $(DIR_PKG_TST) -type f -name '*.c' 2>/dev/null))\n"
		    "PKGTST_H = $(shell find $(DIR_PKG_TST) -type f -name '*.h' 2>/dev/null)\n"
		    "PKGINC_H = $(shell find $(DIR_PKG_INC) -type f -name '*.h' 2>/dev/null)\n"
		    "\n"
		    "PKGSRC_OBJ = $(patsubst $(DIR_PKG_SRC)%.c,$(DIR_OUT_INT_SRC)%.o,$(PKGSRC_C))\n"
		    "PKGSRC_GCDA = $(patsubst %.o,%.gcda,$(PKGSRC_OBJ))\n"
		    "PKGDRV_OBJ = $(patsubst $(DIR_PKG_DRV)%.c,$(DIR_OUT_DRV_PKG)%.o,$(PKGDRV_C))\n"
		    "PKGDRV_GCDA = $(patsubst %.o,%.gcda,$(PKGDRV_OBJ))\n"
		    "PKGTST_OBJ = $(patsubst $(DIR_PKG_TST)%.c,$(DIR_OUT_INT_TST)%.o,$(PKGTST_C))\n"
		    "PKGTST_GCDA = $(patsubst %.o,%.gcda,$(PKGTST_OBJ))\n"
		    "\n"
		    "ARCH = $1\n"
		    "CONFIG = $2\n"
		    "\n"
		    ".PHONY: all test cov FORCE\n"
		    "\n"
		    "all:\n"
		    "\n"
		    "" EXPECTED_BUILD_FLAGS ""
		    "cbuild_run = $(if $(CBUILD_LAUNCHER),\"$$CBUILD_LAUNCHER\" --run)\n"
		    "COV_PROFILE_DIR = $(abspath $(DIR_OUT_INT)$(PN)/cov)\n"
		    "\n",
		    4033);
	EXPECT_STRN(tmp.data + 4033,
		    "define _test\n"
		    "$(PN)_$(TN)_$(ARCH)_$(CONFIG) := $(DIR_OUT_TST_FILE)\n"
		    "\n"
		    "all: $(if $(filter $(CONFIG),$(CONFIGS)),$(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile)\n"
		    "\n"
		    "test: $(if $(filter $(CONFIG),$(CONFIGS)),$(PN)_$(TN)_$(ARCH)_$(CONFIG)/test)\n"
		    "\n"
		    ".PHONY: $(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile $(PN)_$(TN)_$(ARCH)_$(CONFIG)/test $(PN)_$(TN)_$(ARCH)_$(CONFIG)/cov\n"
		    "\n"
		    "$(PN)_$(TN)_$(ARCH)_$(CONFIG)/compile: $(DIR_OUT_TST_FILE)\n"
		    "\n"
		    "$(PN)_$(TN)_$(ARCH)_$(CONFIG)/test: $(DIR_OUT_INT)$(PN)/.test\n"
		    "\n"
		    "$(DIR_OUT_INT)$(PN)/.test: $(DIR_OUT_TST_FILE)\n"
		    "\t$$(cbuild_run) $(DIR_OUT_TST_FILE)\n"
		    "\t@touch $(DIR_OUT_INT)$(PN)/.test\n"
		    "\n"
		    "ifeq ($(CONFIG),Coverage)\n"
		    "cov_$(ARCH)_$(CONFIG): $(DIR_OUT_INT)$(PN)/lcov.info\n"
		    "\n"
		    "$(PN)_$(TN)_$(ARCH)_$(CONFIG)/cov: $(DIR_OUT_INT)$(PN)/lcov.info\n"
		    "ifneq ($(PKGSRC_GCDA)$(PKGDRV_GCDA),)\n"
		    "\tmkdir -pv $(DIR_TMP_COV)\n"
		    "\tgenhtml -q -o $(DIR_TMP_COV) $$^\n"
		    "ifeq ($(OPEN),1)\n"
		    "\t$$(cbuild_run) open $(DIR_TMP_COV)index.html\n"
		    "endif\n"
		    "endif\n"
		    "\n"
		    "$(DIR_OUT_INT)$(PN)/lcov.info: $(DIR_OUT_TST_FILE)\n"
		    "\trm -rf $(COV_PROFILE_DIR)\n"
		    "\tmkdir -p $(COV_PROFILE_DIR)/capture\n"
		    "\t$$(cbuild_run) env GCOV_PREFIX=$(COV_PROFILE_DIR) GCOV_PREFIX_STRIP=0 $(DIR_OUT_TST_FILE)\n"
		    "ifneq ($(PKGSRC_GCDA)$(PKGDRV_GCDA),)\n"
		    "\tfor data in $(abspath $(PKGSRC_GCDA) $(PKGDRV_GCDA)); do if [ -f \"$(COV_PROFILE_DIR)$$$$data\" ]; then "
		    "dir=\"$(COV_PROFILE_DIR)/capture$$$${data%/*}\"; mkdir -p \"$$$$dir\" && "
		    "cp \"$(COV_PROFILE_DIR)$$$$data\" \"$$$${data%.gcda}.gcno\" \"$$$$dir\" || exit 1; fi; done\n"
		    "\tlcov -q -c -o $$@.tmp -d $(COV_PROFILE_DIR)/capture --include \"$(abspath $(DIR_PKG))/*\" $(LCOV_IGNORE_UNUSED) "
		    "--exclude \"*/test/*\" "
		    "--exclude \"*/example/*\"\n"
		    "\tmv $$@.tmp $$@\n"
		    "endif\n"
		    "\trm -rf $(COV_PROFILE_DIR)\n"
		    "\n"
		    "else\n"
		    "$(PN)_$(TN)_$(ARCH)_$(CONFIG)/cov: $(PN)_$(TN)_$(ARCH)_Coverage/cov\n"
		    "\n"
		    "endif\n"
		    "$(DIR_OUT_TST_FILE): $($(PN)_$(TN)_DRIVERS:%=$(DIR_OUT_DRV)%) $(PKGTST_OBJ) "
		    "$($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG)))\n"
		    "\t$$(call cbuild_progress,$(PN)_$(TN))\n"
		    "\t@mkdir -pv $$(@D)\n"
		    "\t$(TCC_$(ARCH)) $(FLAGS_$(ARCH)) $(LDFLAGS) $(LDFLAGS_$(CONFIG)) -o $$@ $(PKGTST_OBJ) "
		    "$($(PN)_$(TN)_DRIVERS:%=$(DIR_OUT_DRV)%) "
		    "$($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG)))\n"
		    "\n"
		    "$(DIR_OUT_INT_TST)%.o: $(DIR_PKG_TST)%.c $(PKGSRC_H) $($(PN)_$(TN)_HEADERS) "
		    "$($(PN)_$(TN)_LIBS_PRIV:%=$$(%_$(ARCH)_$(CONFIG))) $(DIR_OUT_INT).flags\n"
		    "\t$$(call cbuild_progress,$(PN)_$(TN))\n"
		    "\t@mkdir -pv $$(@D)\n"
		    "\t$(TCC_$(ARCH)) $(FLAGS_$(ARCH)) -c $(DIR_PKG_TST:%=-I%) $($(PN)_$(TN)_INCLUDE_PRIV:%=-I%) "
		    "$($(PN)_$(TN)_INCLUDE:%=-I%) $(CFLAGS) $(CFLAGS_$(CONFIG)) -o $$@ $$<\n"
		    "\n"
		    "endef\n"
		    "\n"
		    "define test\n"
		    "$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _test,$(a),$(c)))))\n"
		    "endef\n"
		    "\n"
		    "ifeq ($(CBUILD_PROGRESS),1)\n"
		    "cbuild_progress = $(if $(cbuild_seen_$1),,$(eval cbuild_seen_$1 := 1)$(info CBUILD_TARGET $1))\n"
		    "endif\n"
		    "\n"
		    "include $(DIR_BUILD)pkg.mk\n"
		    "\n"
		    "define _cov\n"
		    ".PHONY: cov_$(ARCH)_$(CONFIG)\n"
		    "\n"
		    "ifeq ($(CONFIG),Coverage)\n"
		    "cov_$(ARCH)_$(CONFIG):\n"
		    "ifneq ($(GCDA_$(ARCH)_$(CONFIG)),)\n"
		    "\tgenhtml -q -o $(DIR_TMP_COV) $$^\n"
		    "ifeq ($(OPEN),1)\n"
		    "\t$$(cbuild_run) open $(DIR_TMP_COV)index.html\n"
		    "endif\n"
		    "endif\n"
		    "\n"
		    "cov: cov_$(ARCH)_$(CONFIG)\n"
		    "\n"
		    "else\n"
		    "cov_$(ARCH)_$(CONFIG): cov_$(ARCH)_Coverage\n"
		    "\n"
		    "endif\n"
		    "endef\n"
		    "\n"
		    "$(foreach a,$(ARCHS),$(foreach c,$(BUILD_CONFIGS),$(eval $(call _cov,$(a),$(c)))))\n"
		    "\n",
		    tmp.len - 4033);

	fs_reads(&com.fs, STRV("pkg.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := pkg\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_TST)\n"
		    "$(eval $(call test))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg(&com, STRV("M")), 0);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_exe)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_exe(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_BIN)\n"
		    "$(eval $(call exe))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_exe_inc_priv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_exe_inc_priv(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_INCLUDE_PRIV := $(DIR_PKG)src\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_BIN)\n"
		    "$(eval $(call exe))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_exe_out)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_exe_out(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(abspath exes)/\n"
		    "$(eval $(call exe))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_exe_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_exe_lib(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV("exe.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := exe\n"
		    "$(PN)_$(TN)_INCLUDE_PRIV := $(_lib_INCLUDE)\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_BIN)\n"
		    "$(PN)_$(TN)_LIBS_PRIV := _lib\n"
		    "$(eval $(call exe))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_exe_drv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_exe_drv(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV("exe.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := exe\n"
		    "$(PN)_$(TN)_INCLUDE_PRIV := $(_drv_INCLUDE)\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_BIN)\n"
		    "$(PN)_$(TN)_DRIVERS := $(_drv_DRIVERS)\n"
		    "$(eval $(call exe))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_lib(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(eval $(call lib))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_lib_inc)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_lib_inc(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_HEADERS := $(PKGINC_H)\n"
		    "$(PN)_$(TN)_INCLUDE := $(DIR_PKG)include\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(eval $(call lib))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_lib_inc_priv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_lib_inc_priv(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_INCLUDE_PRIV := $(DIR_PKG)src\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(eval $(call lib))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_lib_out)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_lib_out(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(abspath libs)/\n"
		    "$(eval $(call lib))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_lib_drv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_lib_drv(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV("lib.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := lib\n"
		    "$(PN)_$(TN)_INCLUDE_PRIV := $(_drv_INCLUDE)\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(eval $(call lib))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_drv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_drv(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(PN)_$(TN)_DRIVERS := $(PKGDRV_C:$(DIR_PKG_DRV)%.c=$(PN)/%.o)\n"
		    "$(eval $(call drv))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_drv_inc)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_drv_inc(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_HEADERS := $(PKGINC_H)\n"
		    "$(PN)_$(TN)_INCLUDE := $(DIR_PKG)include\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(eval $(call drv))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_drv_inc_priv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_drv_inc_priv(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_INCLUDE_PRIV := $(DIR_PKG)drivers\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(eval $(call drv))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_drv_out)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_drv_out(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(abspath libs)/\n"
		    "$(eval $(call drv))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_drv_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_drv_lib(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV("drv.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := drv\n"
		    "$(PN)_$(TN)_INCLUDE_PRIV := $(_lib_INCLUDE)\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(PN)_$(TN)_LIBS := _lib\n"
		    "$(eval $(call drv))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_test)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_test(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_TST)\n"
		    "$(eval $(call test))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_test_out)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_test_out(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(abspath tests)/\n"
		    "$(eval $(call test))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_test_inc_priv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_test_inc_priv(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_INCLUDE_PRIV := $(DIR_PKG)test\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_TST)\n"
		    "$(eval $(call test))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_test_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_test_lib(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV("test.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := test\n"
		    "$(PN)_$(TN)_INCLUDE_PRIV := $(_lib_INCLUDE)\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_TST)\n"
		    "$(PN)_$(TN)_LIBS_PRIV := _lib\n"
		    "$(eval $(call test))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_test_drv)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_test_drv(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_TST)\n"
		    "$(PN)_$(TN)_DRIVERS := $(__DRIVERS)\n"
		    "$(eval $(call test))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_multi)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_multi(&com, STRV("M")), 0);

	char buf[256] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV("./a/.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := a\n"
		    "$(PN)_DIR := a" SEP "\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_BIN)\n"
		    "$(eval $(call exe))\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("./b/.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := b\n"
		    "$(PN)_DIR := b" SEP "\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_BIN)\n"
		    "$(eval $(call exe))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_depends)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_depends(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV("./lib/.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := lib\n"
		    "$(PN)_DIR := lib" SEP "\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(eval $(call lib))\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("./exe/.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := exe\n"
		    "$(PN)_DIR := exe" SEP "\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_BIN)\n"
		    "$(PN)_$(TN)_LIBS_PRIV := lib_\n"
		    "$(eval $(call exe))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_rdepends)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_rdepends(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV("./base/.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := base\n"
		    "$(PN)_DIR := base" SEP "\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(eval $(call lib))\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("./lib1/.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := lib1\n"
		    "$(PN)_DIR := lib1" SEP "\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(PN)_$(TN)_LIBS := base_\n"
		    "$(eval $(call lib))\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("./lib2/.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := lib2\n"
		    "$(PN)_DIR := lib2" SEP "\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(PN)_$(TN)_LIBS := base_\n"
		    "$(eval $(call lib))\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("./exe/.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := exe\n"
		    "$(PN)_DIR := exe" SEP "\n"
		    "TN := \n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_BIN)\n"
		    "$(PN)_$(TN)_LIBS_PRIV := lib1_ lib2_ base_\n"
		    "$(eval $(call exe))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_ext_unknown)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_unknown(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath $(DIR_OUT_EXT))/\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_ext_uri)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_uri(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "$(PN)_URI := url\n"
		    "$(PN)_URI_FILE := file\n"
		    "$(PN)_URI_NAME := name\n"
		    "$(PN)_URI_ROOT := main\n"
		    "TN := \n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath $(DIR_OUT_EXT))/\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_ext_cmd)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_cmd(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath $(DIR_OUT_EXT))/\n"
		    "$(PN)_$(TN)_PREP = prep $(abspath $(DIR_PROJ))/cmake\n"
		    "$(PN)_$(TN)_CONF = conf\n"
		    "$(PN)_$(TN)_COMP = comp\n"
		    "$(PN)_$(TN)_INST = inst\n"
		    "$(PN)_$(TN)_TGT = out\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_ext_out)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_out(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath exts)/\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_ext_inc)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_inc(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_INCLUDE := $(DIR_TMP_EXT_PKG_SRC_ROOT)include\n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath $(DIR_OUT_EXT))/\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_ext_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_lib(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath $(DIR_OUT_EXT))/\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_ext_exe)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_exe(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := \n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath $(DIR_OUT_EXT))/\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_ext_zip)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_zip(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "$(PN)_URI := url\n"
		    "$(PN)_URI_FILE := file\n"
		    "$(PN)_URI_NAME := name-1.0\n"
		    "$(PN)_URI_ROOT := main\n"
		    "$(eval $(call fetch_wget))\n"
		    "$(eval $(call ext_zip))\n"
		    "TN := \n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath $(DIR_OUT_EXT))/\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_ext_tar)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_tar(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV(".mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "$(PN)_URI := url\n"
		    "$(PN)_URI_FILE := file\n"
		    "$(PN)_URI_NAME := name-1.0\n"
		    "$(PN)_URI_ROOT := main\n"
		    "$(eval $(call fetch_wget))\n"
		    "$(eval $(call ext_tar))\n"
		    "TN := \n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath $(DIR_OUT_EXT))/\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_ext_dep_lib)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_dep_lib(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV("lib.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := lib\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_LIB)\n"
		    "$(eval $(call lib))\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("ext.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := ext\n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath $(DIR_OUT_EXT))/\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

TEST(gen_make_pkg_ext_dep_exe)
{
	START;

	t_gen_common_t com = {0};
	EXPECT_EQ(t_gen_pkg_ext_dep_exe(&com, STRV("M")), 0);

	char buf[512] = {0};
	str_t tmp     = STRB(buf, 0);

	fs_reads(&com.fs, STRV("exe.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := exe\n"
		    "$(PN)_$(TN)_OUT = $(DIR_OUT_BIN)\n"
		    "$(eval $(call exe))\n",
		    tmp.len);

	fs_reads(&com.fs, STRV("ext.mk"), &tmp);
	EXPECT_STRN(tmp.data,
		    "PN := \n"
		    "$(PN)_DIR :=\n"
		    "TN := ext\n"
		    "$(PN)_$(TN)_SRC = $(abspath $(DIR_TMP_EXT_PKG_SRC_ROOT))/\n"
		    "$(PN)_$(TN)_BUILD = $(abspath $(DIR_TMP_EXT_PKG_BUILD))/\n"
		    "$(PN)_$(TN)_OUT = $(abspath $(DIR_OUT_EXT))/\n"
		    "$(eval $(call ext))\n",
		    tmp.len);

	t_gen_free(&com);

	END;
}

STEST(gen_make)
{
	SSTART;

	RUN(gen_make_null);
	RUN(gen_make_init_oom);
	RUN(gen_make_proj_build_dir);
	RUN(gen_make_proj_empty);
	RUN(gen_make_proj_name);
	RUN(gen_make_proj_unknown);
	RUN(gen_make_proj_exe);
	RUN(gen_make_proj_lib);
	RUN(gen_make_proj_local_lib);
	RUN(gen_make_proj_ext);
	RUN(gen_make_proj_test);
	RUN(gen_make_pkg);
	RUN(gen_make_pkg_exe);
	RUN(gen_make_pkg_exe_inc_priv);
	RUN(gen_make_pkg_exe_out);
	RUN(gen_make_pkg_exe_lib);
	RUN(gen_make_pkg_exe_drv);
	RUN(gen_make_pkg_lib);
	RUN(gen_make_pkg_lib_inc);
	RUN(gen_make_pkg_lib_inc_priv);
	RUN(gen_make_pkg_lib_out);
	RUN(gen_make_pkg_lib_drv);
	RUN(gen_make_pkg_drv);
	RUN(gen_make_pkg_drv_inc);
	RUN(gen_make_pkg_drv_inc_priv);
	RUN(gen_make_pkg_drv_out);
	RUN(gen_make_pkg_drv_lib);
	RUN(gen_make_pkg_test);
	RUN(gen_make_pkg_test_inc_priv);
	RUN(gen_make_pkg_test_out);
	RUN(gen_make_pkg_test_lib);
	RUN(gen_make_pkg_test_drv);
	RUN(gen_make_pkg_multi);
	RUN(gen_make_pkg_depends);
	RUN(gen_make_pkg_rdepends);
	RUN(gen_make_pkg_ext_unknown);
	RUN(gen_make_pkg_ext_uri);
	RUN(gen_make_pkg_ext_cmd);
	RUN(gen_make_pkg_ext_out);
	RUN(gen_make_pkg_ext_inc);
	RUN(gen_make_pkg_ext_lib);
	RUN(gen_make_pkg_ext_exe);
	RUN(gen_make_pkg_ext_zip);
	RUN(gen_make_pkg_ext_tar);
	RUN(gen_make_pkg_ext_dep_lib);
	RUN(gen_make_pkg_ext_dep_exe);

	SEND;
}
