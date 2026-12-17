#include "cbuild_output.h"

#include "cproc.h"
#include "mem.h"

static int is_diagnostic(strv_t line, int *diagnostic)
{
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

	return *diagnostic;
}

static strv_t progress_target(strv_t line)
{
	const char *start = strv_find(line, STRV(" Building C object "));
	if (start) {
		strv_t rest = strv_skip(line, (size_t)(start - line.data));
		start	    = strv_find(rest, STRV("CMakeFiles/"));
		if (!start) {
			start = strv_find(rest, STRV("CMakeFiles\\"));
		}
		if (start) {
			rest		= strv_skip(rest, (size_t)(start - rest.data) + STRV("CMakeFiles/").len);
			const char *end = strv_find(rest, STRV(".dir/"));
			if (!end) {
				end = strv_find(rest, STRV(".dir\\"));
			}
			if (end) {
				return STRVN(rest.data, (size_t)(end - rest.data));
			}
		}
	}

	const char *end = strv_find(line, STRV(".vcxproj -> "));
	if (end) {
		strv_t target;
		strv_rsplit(STRVN(line.data, (size_t)(end - line.data)), '/', NULL, &target);
		strv_rsplit(target, '\\', NULL, &target);
		return target;
	}

	return STRV_NULL;
}

int cbuild_ninja_failure(strv_t line, int in_failure)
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

cbuild_line_t cbuild_parse_line(cbuild_output_t *output, build_command_t command, strv_t line)
{
	strv_t spaces  = STRV(" \t");
	strv_t content = strv_skip(line, strv_span(line, spaces));
	size_t node    = strv_span(content, STRV("0123456789:"));
	if (node && node < content.len && content.data[node] == '>') {
		content = strv_skip(content, node + 1);
		content = strv_skip(content, strv_span(content, spaces));
	}

	strv_t coverage = STRV("CBUILD_COVERAGE ");
	if (strv_starts_with(content, coverage)) {
		return (cbuild_line_t){.summary = strv_skip(content, coverage.len)};
	}

	strv_t name = marker_target(strv_starts_with(content, STRV("-- ")) ? strv_skip(content, 3) : content);
	if (name.len) {
		return (cbuild_line_t){.target = name, .marker = 1};
	}

	output->ninja_failure = cbuild_ninja_failure(line, output->ninja_failure);
	if (output->ninja_failure) {
		output->saw_ninja_failure = 1;
		return (cbuild_line_t){0};
	}

	if (strv_find(line, STRV(": ***"))) {
		output->diagnostic = 0;
		return (cbuild_line_t){.diagnostic = output->reported_error};
	}

	if (is_diagnostic(line, &output->diagnostic)) {
		output->reported_error = 1;
		return (cbuild_line_t){.diagnostic = 1};
	}

	return (cbuild_line_t){.target = command == BUILD_COMPILE_CMAKE ? progress_target(content) : STRV_NULL};
}

typedef struct make_plan_s {
	str_t line;
	uint total;
} make_plan_t;

static cerr_t read_make_plan(FILE *stream, void *user)
{
	make_plan_t *output = user;
	cerr_t status;
	while ((status = str_readline(&output->line, stream)) == CERR_OK) {
		if (marker_target(STRVS(output->line)).len) {
			output->total++;
		}
	}

	return status == CERR_END ? CERR_OK : status;
}

uint cbuild_make_count(const char *const argv[], size_t argc)
{
	size_t size	     = (argc + 2) * sizeof(*argv);
	const char **preview = mem_alloc(size);
	if (!preview) {
		return 0;
	}

	mem_copy(preview, size, argv, argc * sizeof(*argv));
	preview[argc]	  = "--dry-run";
	preview[argc + 1] = NULL;
	make_plan_t plan  = {.line = strz(4096)};
	int code;
	if (!plan.line.data || cproc_run_capture(preview, read_make_plan, &plan, &code) != CERR_OK || code != 0) {
		plan.total = 0;
	}

	str_free(&plan.line);
	mem_free(preview, size);
	return plan.total;
}
