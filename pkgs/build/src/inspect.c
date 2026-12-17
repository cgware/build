#include "inspect.h"

#include "args.h"
#include "cbuild.h"
#include "proj_view.h"

#include <stdio.h>

void inspect_usage(void)
{
	fputs("Read-only commands (offline):\n"
	      "  build inspect [--json]      Describe the project and its targets\n"
	      "  build targets               List package:target names\n"
	      "  build deps [--tree]         Show direct dependencies or a tree\n"
	      "  build explain package:name  Describe one target\n"
	      "  build validate              Check configuration and dependency graphs\n"
	      "  build doctor                Validate and check local build tools\n"
	      "  Options: -p <project> -a <arch> -c <config>\n\n",
	      stderr);
}

int inspect_parse(inspection_t *options, int argc, const char **argv)
{
	static const strv_t commands[] = {
		[INSPECT_PROJECT]  = STRVT("inspect"),
		[INSPECT_TARGETS]  = STRVT("targets"),
		[INSPECT_DEPS]	   = STRVT("deps"),
		[INSPECT_EXPLAIN]  = STRVT("explain"),
		[INSPECT_VALIDATE] = STRVT("validate"),
		[INSPECT_DOCTOR]   = STRVT("doctor"),
	};
	cbuild_options_t defaults = cbuild_defaults();
	*options = (inspection_t){.project = defaults.project, .arch = defaults.arch, .config = defaults.config};
	size_t i = 0;
	while (i < sizeof(commands) / sizeof(*commands) && !strv_eq(strv_cstr(argv[0]), commands[i])) {
		i++;
	}

	if (i == sizeof(commands) / sizeof(*commands)) {
		fprintf(stderr, "Unknown command '%s'\n", argv[0]);
		inspect_usage();
		return 1;
	}

	options->command = (inspect_command_t)i;
	if (options->command == INSPECT_EXPLAIN) {
		if (argc < 2 || argv[1][0] == '-') {
			fputs("Expected build explain package:target\n", stderr);
			return 1;
		}
		options->target = strv_cstr(argv[1]);
		argv++;
		argc--;
	}

	opt_t opts[] = {
		OPT('p', "project", OPT_STR, "<path>", "Project directory", &options->project, {0}, OPT_OPT),
		OPT('a', "arch", OPT_STR, "<arch>", "Output architecture", &options->arch, {0}, OPT_OPT),
		OPT('c', "config", OPT_STR, "<config>", "Output configuration", &options->config, {0}, OPT_OPT),
		OPT(0, "json", OPT_NONE, NULL, "Print JSON", &options->json, {0}, OPT_OPT),
		OPT(0, "tree", OPT_NONE, NULL, "Print dependency tree", &options->tree, {0}, OPT_OPT),
	};

	if (args_parse(argc, argv, opts, sizeof(opts), DST_FILE(stderr))) {
		return 1;
	}

	if ((options->json && options->command != INSPECT_PROJECT) || (options->tree && options->command != INSPECT_DEPS)) {
		inspect_usage();
		return 1;
	}

	if (!proj_view_options_valid(options->arch, options->config)) {
		fputs("Specify a single architecture and configuration\n", stderr);
		return 1;
	}

	return 0;
}

static void write_text(strv_t value)
{
	if (value.len) {
		fwrite(value.data, 1, value.len, stdout);
	}
}

static void write_name(const target_view_t *target)
{
	write_text(target->package);
	putchar(':');
	write_text(target->name);
}

static void write_names(target_view_t *const *targets, uint count)
{
	for (uint i = 0; i < count; i++) {
		if (i) {
			fputs(", ", stdout);
		}
		write_name(targets[i]);
	}
}

static void write_deps(const target_view_t *target)
{
	write_names(target->deps, target->dep_count);
	for (uint i = 0; i < target->unresolved.cnt; i++) {
		const strv_t *name = arr_get(&target->unresolved, i);
		fputs(i ? ", " : "\n  unresolved: ", stdout);
		write_text(*name);
	}
}

static void describe(const target_view_t *target)
{
	write_name(target);
	printf("\n  type: %s\n  sources: ", target->type);
	write_text(STRVS(target->source));
	fputs("\n  dependencies: ", stdout);
	write_deps(target);
	fputs("\n  output: ", stdout);
	write_text(target->output.len ? STRVS(target->output) : STRV("(none)"));
	putchar('\n');
}

static void tree_item(void *user, const target_view_t *target, uint depth, int repeated)
{
	(void)user;
	printf("%*s", (int)(depth * 2), "");
	write_name(target);
	if (repeated) {
		puts(" (already shown)");
		return;
	}
	putchar('\n');
	for (uint i = 0; i < target->unresolved.cnt; i++) {
		const strv_t *name = arr_get(&target->unresolved, i);
		printf("%*s", (int)((depth + 1) * 2), "");
		write_text(*name);
		puts(" (unresolved)");
	}
}

static void print_tool(void *user, const char *name, int found)
{
	(void)user;
	printf("%s: %s\n", name, found ? "found" : "missing from PATH");
}

static int report_project(const inspection_t *options, const proj_view_t *view)
{
	if (options->json) {
		return proj_view_json(view, DST_STD());
	}
	if (options->tree) {
		return proj_view_walk(view, tree_item, NULL);
	}
	if (options->command == INSPECT_EXPLAIN) {
		const target_view_t *target = proj_view_find(view, options->target);
		if (!target) {
			fprintf(stderr,
				"Unknown target '%.*s'. Use 'build targets' to list package:target names.\n",
				(int)options->target.len,
				options->target.data);
			return 1;
		}
		describe(target);
		if (target->dependent_count) {
			fputs("  required by: ", stdout);
			write_names(target->dependents, target->dependent_count);
			putchar('\n');
		}
		return 0;
	}
	for (uint i = 0; i < view->count; i++) {
		const target_view_t *target = view->targets[i];
		if (options->command == INSPECT_PROJECT) {
			describe(target);
		} else {
			write_name(target);
			if (options->command == INSPECT_DEPS) {
				fputs(" -> ", stdout);
				write_deps(target);
			}
			putchar('\n');
		}
	}
	return 0;
}

int inspect_project(const inspection_t *options, const proj_t *proj)
{
	int failed = options->command == INSPECT_DOCTOR && cbuild_check_tools(print_tool, NULL);
	if (options->command == INSPECT_VALIDATE || options->command == INSPECT_DOCTOR) {
		if (proj_validate(proj, DST_FILE(stderr))) {
			return 1;
		}
		printf("Valid project (%u packages, %u targets)\n", proj->pkgs.cnt, proj->targets.cnt);
	} else {
		if (!options->json) {
			proj_print_missing(proj, DST_FILE(stderr));
		}

		proj_view_t view;
		if (proj_view_init(&view, proj, options->arch, options->config, DST_FILE(stderr))) {
			return 1;
		}
		failed = report_project(options, &view);
		proj_view_free(&view);
	}
	return failed || fflush(stdout) || ferror(stdout);
}
