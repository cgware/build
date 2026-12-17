#include "gen_file.h"

#include "path.h"

int gen_file(fs_t *fs, strv_t build_dir, strv_t name, strv_t contents)
{
	path_t path;
	void *file;
	if (!path_init(&path, build_dir) || !path_push(&path, name) || fs_open(fs, STRVS(path), "w", &file)) {
		return 1;
	}

	int ret = fs_writes(fs, file, contents);
	return fs_close(fs, file) || ret;
}
