# build

[![Coverage Status](https://coveralls.io/repos/github/cgware/build/badge.svg)](https://coveralls.io/github/cgware/build)
[![build](https://github.com/cgware/build/actions/workflows/build.yml/badge.svg)](https://github.com/cgware/build/actions/workflows/build.yml)

## Inspect a project offline

Run these commands from the project root, or append `-p <directory>`.
They read project files, local dependencies and existing checkouts under
`tmp/ext`. They never fetch dependencies, run build commands, generate files
or open build logs. Both Debug and Release binaries can inspect a project
on a read-only filesystem.

| Command | Result |
| --- | --- |
| `build inspect --json` | Print one JSON document. Omit `--json` for text. |
| `build targets` | List one `package:target` per line. |
| `build deps --tree` | Show shared dependencies once per tree walk. Omit `--tree` for direct edges. |
| `build explain cbuild:test` | Show the target's sources, direct dependencies, output and any direct dependents. |
| `build validate` | Check project loading, dependency resolution, target types and cycles. |
| `build doctor` | Validate and look for local tools on `PATH` without executing them. |

Use `-a x64 -c Release` to preview a different output path. The defaults are
`host` and `Debug`. Output paths describe expected artifacts, which may not
exist yet. Targets without a standalone artifact have a null `output`.

For example, to select a test target from the JSON report, run

```sh
build inspect --json | jq '.targets[] | select(.package == "cbuild" and .target == "test")'
```

```json
{
  "package": "cbuild",
  "target": "test",
  "type": "test",
  "sources": ["pkgs/cbuild/test"],
  "dependencies": ["cbuild:cbuild", "cbuild:drivers", "cparse:cparse", "ctest:ctest", "cutils:cutils"],
  "output": "bin/host-Debug/test/cbuild"
}
```

The document contains `project`, `architecture`, `configuration`, `missing` and
`targets`. When a remote checkout is missing, inspection still reports the
available targets. Check `missing` for checkout names and each target's
optional `unresolved` array for references that could not be resolved.
Both `validate` and `doctor` exit nonzero for incomplete projects. Diagnostics
go to standard error.

## Use the compilation database

Run `build` or `build -g C` to create `compile_commands.json` in the project
root for clangd and other C tooling. With `-p`, the file goes in the selected
project. The database includes sources from libraries, executables, drivers,
tests, and dependencies built by the project.

`build -C` refreshes the database from the existing build files, even when
all objects are up to date. Run a normal build after changing the project
layout or CMake configuration. `build -S` only generates build files and leaves
the database untouched.

Each selected architecture and configuration gets its own entry per source.
For example, `build -a "x64 x86" -c "Debug Release"` puts x64 Debug first
for editors. `build -t cov` exports Coverage commands. When combined with
other targets, coverage preserves the main build's database.

GNU Make 4.0 or newer uses the same compiler and flags as the object recipes.
CMake uses its native export with Makefile and Ninja generators. Ninja
Multi-Config requires CMake 3.19 or newer for database generation. Visual
Studio and Xcode generators leave the database untouched.

## Test the examples

From the project root, pass the build executable, generator, target
architecture and an optional example name. Quote multiple architectures
to test them together in one build.

```sh
./scripts/test.sh ./bin/x64-Release/bin/build ninja x64
./scripts/test.sh ./bin/x86-Release/bin/build ninja-multi "host x86 x64" 03_lib_test
```

Linux supports `make`, `cmake` (Unix Makefiles), `ninja` and `ninja-multi`.
On Windows, use PowerShell 7 and the Visual Studio generator.

```powershell
./scripts/test.bat ./bin/x64-Release/bin/build.exe msvc host
```

CI runs each generator with both the x86 and x64 Release executables.
Each executable builds every supported example for `host`, `x86` and `x64`
together, checking Debug and Release outputs for each target architecture.
Linux also runs coverage. Set `TEST_QUICK=1` for Debug only or `TEST_JOBS`
to change the number of examples run in parallel (up to four by default).
The scripts clean each selected example's build directories. Run different
generators in separate checkouts if testing them concurrently.

## Run tests with sanitizers

Select `ASan` for AddressSanitizer or `UBSan` for UndefinedBehaviorSanitizer.
Both Make and CMake support these configurations with GCC and Clang when
the corresponding sanitizer runtime is installed.

```sh
build -g M -c ASan -t "all test"
build -g C -c UBSan -t "all test"
```

Use `-c "ASan UBSan"` to run both configurations in one invocation.
Host builds write to `bin/host-ASan/` and `bin/host-UBSan/`. Both include
debug symbols and preserve frame pointers. UBSan stops on the first error.
On Linux, CI sets `ASAN_OPTIONS=detect_leaks=1:halt_on_error=1` to check
for leaks at process exit.

With MSVC, the CMake generator supports `ASan` when the AddressSanitizer
component is installed. MSVC does not support `UBSan`.

## Collect coverage

With GCC, LCOV and genhtml installed, run `build -t cov`. Make and CMake
build the tests and their dependencies in the separate `Coverage`
configuration. Each invocation reruns the tests with fresh counters and
reuses unchanged objects. Debug and Release stay uninstrumented.

| Command | Result |
| --- | --- |
| `build -t cov` | Print line, function, and branch coverage and the report path. |
| `build -t cov -O 1` | Also open the HTML report. |
| `build -a "x64 x86" -t cov` | Merge both architectures into one report. |
| `build -t "all test cov"` | Build and test the selected configuration, then collect coverage separately. |
| `build -c Coverage` | Build instrumented application and test binaries without collecting a report. |
| `build -c Coverage -t test` | Run the usual test target with instrumentation. |

The branch count shows how many possible outcomes the tests exercised.
The summary omits this row when there are no branches to measure.

Both generators use the same generated shell script to produce
`tmp/report/cov/lcov.info` and `tmp/report/cov/index.html`. Failed tests
or report generation leave the previous successful report in place.
When rebuilding this project, use the bootstrap, Debug or Release CLI so
the running process cannot write counters for an older version of itself.

## Using cbuild from C

Link the `cbuild` target to use the project model and its registered drivers.
For example, an editor can write the same JSON as `build inspect --json` to
a file or buffer using an initialized filesystem and a `dst_t` destination.

```c
#include "cbuild.h"
#include "proj_view.h"

int inspect_json(fs_t *fs, strv_t directory, dst_t output, dst_t errors)
{
    proj_t project;
    if (proj_load(&project, fs, directory, CONFIG_FS_OFFLINE, ALLOC_STD, DST_NONE(), errors)) {
        return 1;
    }

    cbuild_options_t opts = cbuild_defaults();
    proj_view_t view;
    int status = proj_view_init(&view, &project, opts.arch, opts.config, errors);
    if (!status) {
        status = proj_view_json(&view, output);
        proj_view_free(&view);
    }
    proj_free(&project);
    return status;
}
```

Use `proj_view_find` for direct and reverse dependencies, `proj_view_walk`
for a dependency tree, and `proj_validate` to require a complete project.
A view borrows the project and the architecture and configuration strings.
Load projects sequentially because the configuration modules share a registry.

For builds, select a driver with `gen_find_param`. Call `cbuild_generate` to
write build files and `cbuild_compile` to pass each command to your own runner.
The runner receives a null-terminated argument vector valid for the duration
of the call. A nonzero return stops the build.
