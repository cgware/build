#include "build_log.h"

#include "cfs.h"
#include "cproc.h"
#include "ctime.h"
#include "mem.h"
#include "str.h"
#include "strbuf.h"

int build_log_prefix(char *prefix, size_t size, strv_t project)
{
	int len = c_sprintf(prefix, size, 0, "%.*s/tmp", (int)project.len, project.data);
	if (len < 0 || (!cfs_isdir(prefix) && cfs_mkdir(prefix) && !cfs_isdir(prefix))) {
		dputf(DST_FILE(stderr), "Cannot create the build log directory under %.*s\n", (int)project.len, project.data);
		return 1;
	}

	char timestamp[CTIME_BUF_SIZE];
	if (c_time_format_utc(timestamp, sizeof(timestamp), c_time())) {
		dputf(DST_FILE(stderr), "Cannot format build log timestamp\n");
		return 1;
	}

	timestamp[10] = 'T';
	timestamp[13] = timestamp[16] = '-';
	len			      = c_sprintf(prefix, size, (size_t)len, "/%sZ-%d", timestamp, cproc_getpid());

	if (len < 0) {
		dputf(DST_FILE(stderr), "Build log path is too long\n");
		return 1;
	}
	return 0;
}

int build_log_open(build_log_t *log, const char *prefix, const char *name)
{
	unsigned int sequence = 0;
	void *file	      = NULL;
	cerr_t err;
	do {
		int len = sequence ? c_sprintf(log->path, sizeof(log->path), 0, "%s-%s-%u.log", prefix, name, sequence)
				   : c_sprintf(log->path, sizeof(log->path), 0, "%s-%s.log", prefix, name);
		if (len < 0) {
			dputf(DST_FILE(stderr), "Build log path is too long\n");
			return 1;
		}

		err = cfs_open_private(log->path, "w+x", &file);
		sequence++;
	} while (err == CERR_EXIST);

	if (err != CERR_OK) {
		dputf(DST_FILE(stderr), "Cannot open %s: %s\n", log->path, cerr_str(err));
		return 1;
	}

	log->file = file;
	return 0;
}

dst_t build_log_dst(const build_log_t *log)
{
	return DST_FILE(log->file);
}

static int show_diagnostic(strv_t line, int *diagnostic)
{
	// CMake and compiler errors often continue on indented lines.
	if (strv_find(line, STRV(": warning:")) || strv_find(line, STRV(": WARNING:")) || strv_starts_with(line, STRV("CMake Warning"))) {
		*diagnostic = 0;
	} else if (strv_find(line, STRV("error:")) || strv_find(line, STRV(" error ")) || strv_find(line, STRV("CMake Error")) ||
		   strv_find(line, STRV(": ERROR:")) || strv_find(line, STRV("undefined reference")) ||
		   strv_find(line, STRV("***Failed")) || strv_find(line, STRV(": fatal:")) || strv_starts_with(line, STRV("fatal:")) ||
		   strv_find(line, STRV("\033[0;31mFAIL ")) || strv_find(line, STRV("\033[0;31mLEAK "))) {
		*diagnostic = 1;
	} else if (!strv_span(line, STRV(" \t\r\n"))) {
		*diagnostic = 0;
	}

	if (*diagnostic) {
		dputs(DST_FILE(stderr), line);
		cfs_flush(stderr);
	}

	return *diagnostic;
}

static strv_t progress_target(str_t *text, size_t off)
{
	// Makefile and Ninja CMake generators name the native target in compile progress.
	str_replace(text, STRV("\\"), STRV("/"), NULL);
	strv_t line	  = strv_skip(STRVS(*text), off);
	const char *start = strv_find(line, STRV(" Building C object "));
	if (start) {
		strv_t rest   = strv_skip(line, (size_t)(start - line.data));
		strv_t marker = STRV("CMakeFiles/");
		start	      = strv_find(rest, marker);
		if (start) {
			rest		= strv_skip(rest, (size_t)(start - rest.data) + marker.len);
			const char *end = strv_find(rest, STRV(".dir/"));
			if (end) {
				return STRVN(rest.data, (size_t)(end - rest.data));
			}
		}
	}

	const char *end = strv_find(line, STRV(".vcxproj -> "));
	if (end) {
		strv_t target;
		strv_rsplit(STRVN(line.data, (size_t)(end - line.data)), '/', NULL, &target);
		return target;
	}

	return STRV_NULL;
}

typedef struct command_output_s {
	build_log_t *log;
	str_t line;
	strbuf_t seen;
	build_command_t command;
	unsigned int total;
	int ninja_failure;
	int saw_ninja_failure;
	int diagnostic;
	int reported_error;
} command_output_t;

// Ninja prints one FAILED block per unsuccessful edge. A new status line
// starts the next edge, even when several jobs finished in parallel.
static int ninja_failure_line(strv_t line, int in_failure)
{
	if (strv_starts_with(line, STRV("FAILED:"))) {
		return 1;
	}

	if (!in_failure || strv_starts_with(line, STRV("ninja: build stopped:"))) {
		return 0;
	}

	if (!strv_starts_with(line, STRV("["))) {
		return 1;
	}

	strv_t digits = STRV("0123456789");
	line	      = strv_skip(line, 1);
	size_t done   = strv_span(line, digits);
	if (!done || done == line.len || line.data[done] != '/') {
		return 1;
	}

	line	     = strv_skip(line, done + 1);
	size_t total = strv_span(line, digits);
	return !(total && strv_starts_with(strv_skip(line, total), STRV("] ")));
}

static strv_t marker_target(strv_t line)
{
	strv_t marker = STRV("CBUILD_TARGET ");
	if (strv_starts_with(line, marker)) {
		strv_t target = strv_skip(line, marker.len);
		strv_t spaces = STRV(" \t\r\n");
		size_t len    = strv_cspan(target, spaces);
		if (len && len + strv_span(strv_skip(target, len), spaces) == target.len) {
			return STRVN(target.data, len);
		}
	}

	return STRV_NULL;
}

static int handle_output_line(command_output_t *output)
{
	strv_t line    = STRVS(output->line);
	strv_t spaces  = STRV(" \t");
	strv_t content = strv_skip(line, strv_span(line, spaces));
	// Parallel MSBuild output can prefix a line with a node number, e.g. "2>  ".
	size_t node = strv_span(content, STRV("0123456789:"));
	if (node && node < content.len && content.data[node] == '>') {
		content = strv_skip(content, node + 1);
		content = strv_skip(content, strv_span(content, spaces));
	}

	// CMake prefixes STATUS messages with "-- ".
	strv_t name = marker_target(strv_starts_with(content, STRV("-- ")) ? strv_skip(content, 3) : content);
	if (!name.len) {
		if (cfs_write(output->log->file, line.data, line.len) || cfs_flush(output->log->file)) {
			return 1;
		}

		output->ninja_failure = ninja_failure_line(line, output->ninja_failure);
		if (output->ninja_failure) {
			output->saw_ninja_failure = 1;
			return 0;
		}

		// Make's exit-status summary is printed with the failure context.
		if (strv_find(line, STRV(": ***"))) {
			output->diagnostic = 0;
			if (output->reported_error) {
				dputs(DST_FILE(stderr), line);
			}
			return 0;
		}

		if (show_diagnostic(line, &output->diagnostic)) {
			output->reported_error = 1;
			return 0;
		}

		if (output->command == BUILD_COMPILE_CMAKE) {
			name = progress_target(&output->line, (size_t)(content.data - line.data));
		}
	}

	if (name.len && strbuf_find(&output->seen, name, NULL)) {
		if (strbuf_add(&output->seen, name, NULL)) {
			return 1;
		}

		unsigned int current = output->seen.off.cnt;
		if (current <= output->total) {
			c_printf("[%u/%u] ", current, output->total);
		} else {
			c_printf("[%u] ", current);
		}

		c_printf("Building %.*s\n", (int)name.len, name.data);
		cfs_flush(stdout);
	}

	return 0;
}

static cerr_t read_make_plan(FILE *stream, void *user)
{
	command_output_t *output = user;
	cerr_t status;
	while ((status = str_readline(&output->line, stream)) == CERR_OK) {
		// The generated Makefile emits one marker per distinct target.
		if (marker_target(STRVS(output->line)).len) {
			output->total++;
		}
	}

	return status == CERR_END ? CERR_OK : status;
}

static void count_make_targets(const char *const argv[], size_t argc, command_output_t *output)
{
	size_t size	     = (argc + 2) * sizeof(*argv);
	const char **preview = mem_alloc(size);
	if (!preview) {
		return;
	}

	mem_copy(preview, size, argv, argc * sizeof(*argv));
	preview[argc]	  = "--dry-run";
	preview[argc + 1] = NULL;
	int code;
	if (cproc_run_capture(preview, read_make_plan, output, &code) != CERR_OK || code != 0) {
		output->total = 0;
	}

	mem_free(preview, size);
}

static int report_failure(FILE *log, const fpos_t *start, str_t *line, const command_output_t *output)
{
	if (output->reported_error && !output->saw_ninja_failure) {
		return 0;
	}

	if (cfs_setpos(log, start)) {
		return 1;
	}

	cerr_t status;
	if (output->saw_ninja_failure) {
		int in_failure = 0;
		while ((status = str_readline(line, log)) == CERR_OK) {
			in_failure = ninja_failure_line(STRVS(*line), in_failure);
			if (in_failure) {
				dputs(DST_FILE(stderr), STRVS(*line));
			}
		}

		return status != CERR_END || cfs_seek_end(log);
	}

	// For failures with no identifiable diagnostic, show the last eight
	// lines of this command. Track file positions so long lines are kept intact.
	enum {
		CONTEXT_LINES = 8
	};

	fpos_t recent[CONTEXT_LINES];
	unsigned int next = 0, count = 0;
	for (;;) {
		fpos_t position;
		if (cfs_getpos(log, &position)) {
			return 1;
		}
		status = str_readline(line, log);
		if (status != CERR_OK) {
			break;
		}
		recent[next] = position;
		next	     = (next + 1) % CONTEXT_LINES;
		if (count < CONTEXT_LINES) {
			count++;
		}
	}

	if (status == CERR_END && count) {
		if (cfs_setpos(log, &recent[count == CONTEXT_LINES ? next : 0])) {
			return 1;
		}
		while ((status = str_readline(line, log)) == CERR_OK) {
			dputs(DST_FILE(stderr), STRVS(*line));
		}
	}

	return status != CERR_END || cfs_seek_end(log);
}

static cerr_t read_output(FILE *stream, void *user)
{
	command_output_t *output = user;
	cerr_t status;
	while ((status = str_readline(&output->line, stream)) == CERR_OK) {
		if (handle_output_line(output)) {
			return CERR_UNKNOWN;
		}
	}

	return status == CERR_END ? CERR_OK : status;
}

int build_log_command(build_log_t *log, const char *const argv[], build_command_t command)
{
	command_output_t output = {.log = log, .line = strz(4096), .command = command};
	int failed		= 1;
	fpos_t start;
	cerr_t err = cfs_getpos(log->file, &start);
	if (err) {
		dputf(DST_FILE(stderr), "Cannot locate build command output: %s\n", cerr_str(err));
	} else if (output.line.data && strbuf_init(&output.seen, 8, 32, ALLOC_STD)) {
		dputs(DST_STD(), STRV("$"));
		size_t argc = 0;
		for (; argv[argc]; argc++) {
			strv_t arg = strv_cstr(argv[argc]);
			c_printf(strv_cspan(arg, STRV(" \t")) < arg.len ? " \"%s\"" : " %s", argv[argc]);
		}

		dputs(DST_STD(), STRV("\n"));
		cfs_flush(stdout);

		if (command == BUILD_COMPILE_MAKE) {
			count_make_targets(argv, argc, &output);
		}

		int exit_code;
		err = cproc_run_capture(argv, read_output, &output, &exit_code);
		if (err != CERR_OK) {
			dputf(DST_FILE(stderr), "Cannot run or capture %s: %s\n", argv[0], cerr_str(err));
		}

		if (err == CERR_OK && exit_code != 0 && report_failure(log->file, &start, &output.line, &output)) {
			dputf(DST_FILE(stderr), "Cannot read failure details from %s\n", log->path);
		}

		failed		   = err != CERR_OK || exit_code != 0;
		unsigned int count = output.seen.off.cnt;
		if (command != BUILD_CONFIGURE_CMAKE && (!output.total || output.total != count)) {
			c_printf("%s %u target%s\n", failed ? "Started" : "Built", count, count == 1 ? "" : "s");
		}
	}

	strbuf_free(&output.seen);
	str_free(&output.line);

	return failed;
}

int build_log_close(build_log_t *log, int failed)
{
	cerr_t io_error = cfs_flush(log->file);
	if (cfs_close(log->file) || io_error) {
		dputf(DST_FILE(stderr), "Cannot save complete build output to %s\n", log->path);
		return 1;
	}

	if (failed) {
		dputf(DST_FILE(stderr), "Build failed. Full log: %s\n", log->path);
	}

	return failed;
}
