#include "gen.h"

gen_driver_t *gen_next(size_t *cursor)
{
	while (DRIVER_START + *cursor < DRIVER_END) {
		driver_t *driver = DRIVER_START + (*cursor)++;
		if (driver->type == GEN_DRIVER_TYPE) {
			return driver->data;
		}
	}
	return NULL;
}

gen_driver_t *gen_find_param(strv_t param)
{
	size_t cursor = 0;
	gen_driver_t *drv;
	while ((drv = gen_next(&cursor))) {
		if (strv_eq(drv->param, param)) {
			return drv;
		}
	}
	return NULL;
}
