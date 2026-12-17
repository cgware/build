#ifndef CBUILD_OUTPUT_H
#define CBUILD_OUTPUT_H

#include "cbuild.h"

// Zero-initialize once per command. Line views borrow the caller's input.
typedef struct cbuild_output_s {
	int ninja_failure;
	int saw_ninja_failure;
	int diagnostic;
	int reported_error;
} cbuild_output_t;

typedef struct cbuild_line_s {
	strv_t target;
	strv_t summary;
	int marker;
	int diagnostic;
} cbuild_line_t;

cbuild_line_t cbuild_parse_line(cbuild_output_t *output, build_command_t command, strv_t line);
int cbuild_ninja_failure(strv_t line, int in_failure);
// Preview a Make invocation. Zero means no targets or unavailable progress.
uint cbuild_make_count(const char *const argv[], size_t argc);

#endif
