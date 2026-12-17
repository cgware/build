#include "build_log.h"

#include "cbuild_output.h"
#include "cfs.h"
#include "cproc.h"
#include "ctime.h"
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

typedef struct command_output_s {
	build_log_t *log;
	str_t line;
	strbuf_t seen;
	build_command_t command;
	unsigned int total;
	int summary;
	cbuild_output_t parser;
} command_output_t;

static int handle_output_line(command_output_t *output)
{
	strv_t line	    = STRVS(output->line);
	cbuild_line_t event = cbuild_parse_line(&output->parser, output->command, line);
	if (event.summary.len) {
		output->summary = 1;
		line		= event.summary;
		dputs(DST_STD(), line);
		cfs_flush(stdout);
	}

	if (!event.marker && (cfs_write(output->log->file, line.data, line.len) || cfs_flush(output->log->file))) {
		return 1;
	}

	if (event.diagnostic) {
		dputs(DST_FILE(stderr), line);
		cfs_flush(stderr);
	}

	strv_t name = event.target;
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

static int report_failure(FILE *log, const fpos_t *start, str_t *line, const command_output_t *output)
{
	if (output->parser.reported_error && !output->parser.saw_ninja_failure) {
		return 0;
	}

	if (cfs_setpos(log, start)) {
		return 1;
	}

	cerr_t status;
	if (output->parser.saw_ninja_failure) {
		int in_failure = 0;
		while ((status = str_readline(line, log)) == CERR_OK) {
			in_failure = cbuild_ninja_failure(STRVS(*line), in_failure);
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
			output.total = cbuild_make_count(argv, argc);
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
		if (!output.summary && command != BUILD_CONFIGURE_CMAKE && (!output.total || output.total != count)) {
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
