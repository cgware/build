#include "build_log.h"

#include "cfs.h"
#include "cproc.h"
#include "ctime.h"
#include "mem.h"
#include "str.h"
#include "strbuf.h"

#include <string.h>

int build_log_prefix(char *prefix, size_t size, strv_t project)
{
	int len = snprintf(prefix, size, "%.*s/tmp", (int)project.len, project.data);
	if (len < 0 || (size_t)len >= size || (!cfs_isdir(prefix) && cfs_mkdir(prefix) && !cfs_isdir(prefix))) {
		fprintf(stderr, "Cannot create the build log directory under %.*s\n", (int)project.len, project.data);
		return 1;
	}
	char timestamp[CTIME_BUF_SIZE];
	if (c_time_format_utc(timestamp, sizeof(timestamp), c_time())) {
		fprintf(stderr, "Cannot format build log timestamp\n");
		return 1;
	}

	timestamp[10] = 'T';
	timestamp[13] = timestamp[16] = '-';
	size_t remaining	      = size - (size_t)len;
	len			      = snprintf(prefix + len, remaining, "/%sZ-%d", timestamp, cproc_getpid());
	if (len < 0 || (size_t)len >= remaining) {
		fprintf(stderr, "Build log path is too long\n");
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
		int len = sequence ? snprintf(log->path, sizeof(log->path), "%s-%s-%u.log", prefix, name, sequence)
				   : snprintf(log->path, sizeof(log->path), "%s-%s.log", prefix, name);
		if (len < 0 || (size_t)len >= sizeof(log->path)) {
			fprintf(stderr, "Build log path is too long\n");
			return 1;
		}
		err = cfs_open_private(log->path, "w+x", &file);
		sequence++;
	} while (err == CERR_EXIST);
	if (err != CERR_OK) {
		fprintf(stderr, "Cannot open %s: %s\n", log->path, cerr_str(err));
		return 1;
	}
	log->file = file;
	return 0;
}

static size_t file_puts(dst_t dst, strv_t str)
{
	return fwrite(str.data, 1, str.len, dst.dst);
}

static size_t file_putv(dst_t dst, const char *fmt, va_list args)
{
	int len = vfprintf(dst.dst, fmt, args);
	return len > 0 ? (size_t)len : 0;
}

dst_t build_log_dst(const build_log_t *log)
{
	return (dst_t){.puts = file_puts, .putv = file_putv, .dst = log->file};
}

static int show_diagnostic(const char *line, int *diagnostic)
{
	// CMake and compiler errors often continue on indented lines.
	if (strstr(line, ": warning:") || strstr(line, ": WARNING:") || strncmp(line, "CMake Warning", 13) == 0) {
		*diagnostic = 0;
	} else if (strstr(line, "error:") || strstr(line, " error ") || strstr(line, "CMake Error") || strstr(line, ": ERROR:") ||
		   strstr(line, "undefined reference") || strstr(line, "***Failed") || strstr(line, ": fatal:") ||
		   strncmp(line, "fatal:", 6) == 0 || strstr(line, "\033[0;31mFAIL ") || strstr(line, "\033[0;31mLEAK ")) {
		*diagnostic = 1;
	} else if (*line != ' ' && *line != '\t' && *line != '\r' && *line != '\n') {
		*diagnostic = 0;
	}
	if (*diagnostic) {
		fputs(line, stderr);
		fflush(stderr);
	}
	return *diagnostic;
}

static strv_t progress_target(char *line)
{
	// Makefile and Ninja CMake generators name the native target in compile progress.
	for (char *p = line; *p; p++) {
		if (*p == '\\') {
			*p = '/';
		}
	}
	char *start = strstr(line, " Building C object ");
	if (start && (start = strstr(start, "CMakeFiles/"))) {
		start += strlen("CMakeFiles/");
		char *end = strstr(start, ".dir/");
		if (end) {
			return STRVN(start, (size_t)(end - start));
		}
	}
	char *end = strstr(line, ".vcxproj -> ");
	if (end) {
		*end  = '\0';
		start = strrchr(line, '/');
		return strv_cstr(start ? start + 1 : line);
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
static int ninja_failure_line(const char *line, int in_failure)
{
	if (strncmp(line, "FAILED:", 7) == 0) {
		return 1;
	}
	if (!in_failure || strncmp(line, "ninja: build stopped:", 21) == 0) {
		return 0;
	}
	if (*line++ != '[') {
		return 1;
	}
	size_t done = strspn(line, "0123456789");
	if (!done || line[done] != '/') {
		return 1;
	}
	line += done + 1;
	size_t total = strspn(line, "0123456789");
	return !(total && line[total] == ']' && line[total + 1] == ' ');
}

static strv_t marker_target(const char *line)
{
	static const char marker[] = "CBUILD_TARGET ";
	if (strncmp(line, marker, sizeof(marker) - 1) == 0) {
		const char *target = line + sizeof(marker) - 1;
		size_t len	   = strcspn(target, " \t\r\n");
		if (len && target[len + strspn(target + len, " \t\r\n")] == '\0') {
			return STRVN(target, len);
		}
	}
	return STRV_NULL;
}

static int handle_output_line(build_log_t *log, char *line, command_output_t *output)
{
	char *content = line + strspn(line, " \t");
	// Parallel MSBuild output can prefix a line with a node number, e.g. "2>  ".
	size_t node = strspn(content, "0123456789:");
	if (node && content[node] == '>') {
		content += node + 1;
		content += strspn(content, " \t");
	}

	// CMake prefixes STATUS messages with "-- ".
	strv_t name = marker_target(strncmp(content, "-- ", 3) == 0 ? content + 3 : content);
	if (!name.len) {
		if (fputs(line, log->file) == EOF || fflush(log->file)) {
			return 1;
		}
		output->ninja_failure = ninja_failure_line(line, output->ninja_failure);
		if (output->ninja_failure) {
			output->saw_ninja_failure = 1;
			return 0;
		}
		// Make's exit-status summary is printed with the failure context.
		if (strstr(line, ": ***")) {
			output->diagnostic = 0;
			if (output->reported_error) {
				fputs(line, stderr);
			}
			return 0;
		}
		if (show_diagnostic(line, &output->diagnostic)) {
			output->reported_error = 1;
			return 0;
		}
		if (output->command == BUILD_COMPILE_CMAKE) {
			name = progress_target(content);
		}
	}
	if (name.len && strbuf_find(&output->seen, name, NULL)) {
		if (strbuf_add(&output->seen, name, NULL)) {
			return 1;
		}
		unsigned int current = output->seen.off.cnt;
		if (current <= output->total) {
			printf("[%u/%u] ", current, output->total);
		} else {
			printf("[%u] ", current);
		}
		printf("Building %.*s\n", (int)name.len, name.data);
		fflush(stdout);
	}
	return 0;
}

// Return 1 for a complete line (including an unterminated final line), 0
// for end of file, and -1 on error.
static int read_line(FILE *file, str_t *line)
{
	char chunk[4096];
	line->len = 0;
	while (fgets(chunk, sizeof(chunk), file)) {
		size_t len = strlen(chunk);
		if (!str_cat(line, STRVN(chunk, len))) {
			return -1;
		}
		if (len && chunk[len - 1] == '\n') {
			if (line->len >= 2 && line->data[line->len - 2] == '\r') {
				line->data[line->len - 2] = '\n';
				line->data[--line->len]	  = '\0';
			}
			break;
		}
	}
	return ferror(file) ? -1 : line->len != 0;
}

static cerr_t read_make_plan(FILE *stream, void *user)
{
	command_output_t *output = user;
	int status;
	while ((status = read_line(stream, &output->line)) > 0) {
		// The generated Makefile emits one marker per distinct target.
		if (marker_target(output->line.data).len) {
			output->total++;
		}
	}
	return status < 0 ? CERR_UNKNOWN : CERR_OK;
}

static void count_make_targets(const char *const argv[], size_t argc, command_output_t *output)
{
	size_t size	     = (argc + 2) * sizeof(*argv);
	const char **preview = mem_alloc(size);
	if (!preview) {
		return;
	}
	memcpy(preview, argv, argc * sizeof(*argv));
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
	if (fsetpos(log, start)) {
		return 1;
	}
	int status;
	if (output->saw_ninja_failure) {
		int in_failure = 0;
		while ((status = read_line(log, line)) > 0) {
			in_failure = ninja_failure_line(line->data, in_failure);
			if (in_failure) {
				fputs(line->data, stderr);
			}
		}
		return status < 0 || fseek(log, 0, SEEK_END);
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
		if (fgetpos(log, &position)) {
			return 1;
		}
		status = read_line(log, line);
		if (status <= 0) {
			break;
		}
		recent[next] = position;
		next	     = (next + 1) % CONTEXT_LINES;
		if (count < CONTEXT_LINES) {
			count++;
		}
	}
	if (status == 0 && count) {
		if (fsetpos(log, &recent[count == CONTEXT_LINES ? next : 0])) {
			return 1;
		}
		while ((status = read_line(log, line)) > 0) {
			fputs(line->data, stderr);
		}
	}
	return status < 0 || fseek(log, 0, SEEK_END);
}

static cerr_t read_output(FILE *stream, void *user)
{
	command_output_t *output = user;
	int status;
	while ((status = read_line(stream, &output->line)) > 0) {
		if (handle_output_line(output->log, output->line.data, output)) {
			return CERR_UNKNOWN;
		}
	}
	return status < 0 ? CERR_UNKNOWN : CERR_OK;
}

int build_log_command(build_log_t *log, const char *const argv[], build_command_t command)
{
	command_output_t output = {.log = log, .line = strz(4096), .command = command};
	int failed		= 1;
	fpos_t start;
	if (fgetpos(log->file, &start)) {
		perror("Cannot locate build command output");
	} else if (output.line.data && strbuf_init(&output.seen, 8, 32, ALLOC_STD)) {
		fputc('$', stdout);
		size_t argc = 0;
		for (; argv[argc]; argc++) {
			printf(strpbrk(argv[argc], " \t") ? " \"%s\"" : " %s", argv[argc]);
		}
		fputc('\n', stdout);
		fflush(stdout);

		if (command == BUILD_COMPILE_MAKE) {
			count_make_targets(argv, argc, &output);
		}
		int exit_code;
		cerr_t err = cproc_run_capture(argv, read_output, &output, &exit_code);
		if (err != CERR_OK) {
			fprintf(stderr, "Cannot run or capture %s: %s\n", argv[0], cerr_str(err));
		}
		if (err == CERR_OK && exit_code != 0 && report_failure(log->file, &start, &output.line, &output)) {
			fprintf(stderr, "Cannot read failure details from %s\n", log->path);
		}
		failed		   = err != CERR_OK || exit_code != 0;
		unsigned int count = output.seen.off.cnt;
		if (command != BUILD_CONFIGURE_CMAKE && (!output.total || output.total != count)) {
			printf("%s %u target%s\n", failed ? "Started" : "Built", count, count == 1 ? "" : "s");
		}
	}
	strbuf_free(&output.seen);
	str_free(&output.line);
	return failed;
}

int build_log_close(build_log_t *log, int failed)
{
	int io_error = ferror(log->file);
	if (fclose(log->file) || io_error) {
		fprintf(stderr, "Cannot save complete build output to %s\n", log->path);
		return 1;
	}
	if (failed) {
		fprintf(stderr, "Build failed. Full log: %s\n", log->path);
	}
	return failed;
}
