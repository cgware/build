"""Run CLI regression tests against a supplied build executable."""

import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import unittest


class CLI(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name) / "demo"
        self.root.mkdir()

    def cli(self, *args, status=0, path=None):
        env = os.environ.copy()
        if path is not None:
            env["PATH"] = str(path)
        result = subprocess.run(
            [BUILD, *args], cwd=self.root, env=env, capture_output=True, text=True, timeout=60
        )
        self.assertEqual(result.returncode, status, result.stdout + result.stderr)
        return result

    def write(self, name, text=""):
        file = self.root / name
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(text, encoding="utf-8")
        return file


class Inspection(CLI):
    def setUp(self):
        super().setUp()
        # Isolate discovery from the host toolchain, including Git.
        self.tools = self.root.parent / "tools"
        self.tools.mkdir()

    def inspect(self, *args):
        result = self.cli("inspect", "--json", *args, path=self.tools)
        self.assertEqual(result.stderr, "")
        return json.loads(result.stdout)

    def test_usage_lists_commands(self):
        usage = self.cli("--help", status=1).stderr
        for command in ("inspect", "targets", "deps", "explain", "validate", "doctor"):
            self.assertIn(f"build {command}", usage)

    def test_project_and_dependencies(self):
        self.write("pkgs/app/src/main.c")
        self.write("pkgs/app/build.cfg", "deps = [math]\n")
        self.write("pkgs/math/src/math.c")
        self.write("pkgs/math/drivers/io.c")
        self.write("pkgs/math/test/main.c")
        report = self.inspect("-a", "x64", "-c", "Release")
        self.assertEqual(report["project"], "demo")
        self.assertEqual(report["architecture"], "x64")
        self.assertEqual(report["configuration"], "Release")
        self.assertEqual(report["missing"], [])
        targets = {f"{t['package']}:{t['target']}": t for t in report["targets"]}
        names = ["app:app", "math:drivers", "math:math", "math:test"]
        self.assertEqual(list(targets), names)
        self.assertEqual(self.cli("targets").stdout.splitlines(), names)
        self.assertIsNone(targets["math:drivers"]["output"])
        self.assertEqual(targets["math:test"], {
            "package": "math", "target": "test", "type": "test",
            "sources": ["pkgs/math/test"], "dependencies": ["math:drivers", "math:math"],
            "output": "bin/x64-Release/test/math" + (".exe" if os.name == "nt" else ""),
        })
        self.assertIn("app:app -> math:drivers, math:math", self.cli("deps").stdout)
        tree = self.cli("deps", "--tree").stdout
        self.assertIn("app:app\n  math:drivers\n  math:math\n", tree)
        self.assertIn("math:test\n  math:drivers (already shown)", tree)
        self.assertIn("required by: app:app, math:test", self.cli("explain", "math:math").stdout)
        self.assertIn("sources: pkgs/math/test", self.cli("inspect").stdout)
        self.assertIn("2 packages, 4 targets", self.cli("validate").stdout)
        self.assertEqual(list(self.root.iterdir()), [self.root / "pkgs"])

    def test_offline_cache(self):
        self.write("src/main.c")
        self.write("build.cfg", 'ext:\n"https://example.invalid/math.git"\n'
                   '"https://example.invalid/io.git"\n\ndeps = [math:math, io]\n')
        report = self.inspect()
        self.assertCountEqual(report["missing"], ["math", "io"])
        self.assertEqual(report["targets"][0]["unresolved"], ["math:math", "io"])
        self.assertEqual(report["targets"][0]["dependencies"], [])
        self.assertIn("math:math (unresolved)", self.cli("deps", "--tree", path=self.tools).stdout)
        self.assertIn("tmp/ext/math", self.cli("validate", status=1, path=self.tools).stderr)
        self.assertFalse((self.root / "tmp").exists())
        self.write("tmp/ext/math/src/math.c")
        self.write("tmp/ext/io/src/io.c")
        report = self.inspect()
        self.assertEqual(report["missing"], [])
        self.assertEqual(report["targets"][0]["dependencies"], ["io:io", "math:math"])
        self.assertNotIn("unresolved", report["targets"][0])
        self.assertFalse((self.root / "tmp/.gitignore").exists())

    def test_uncached_remote_only(self):
        self.write("build.cfg", 'ext:\n"https://example.invalid/math.git"\n\n')
        report = self.inspect()
        self.assertEqual(report["targets"], [])
        self.assertEqual(report["missing"], ["math"])
        self.assertFalse((self.root / "tmp").exists())

    def test_external_output(self):
        self.write("sub/build.cfg", 'uri = "https://example.invalid/lib-1.zip"\n\n'
                   '[+tgt:core]\nout = "${DIR_OUT}custom"\nlib = "${PN}-${TN}${EXT_LIB}"\n')
        target, = self.inspect("-p", "sub")["targets"]
        self.assertEqual(target["type"], "external")
        self.assertEqual(target["sources"], [])
        suffix = ".lib" if os.name == "nt" else ".a"
        self.assertEqual(target["output"], "bin/host-Debug/custom/sub-core" + suffix)
        self.assertEqual(list((self.root / "sub").iterdir()), [self.root / "sub/build.cfg"])

    @unittest.skipIf(os.name == "nt", "Windows filenames cannot contain quotes or tabs")
    def test_json_escaping(self):
        name = 'lib"quoted\t'
        self.write(f"{name}/src/lib.c")
        report = self.inspect("-p", name)
        self.assertEqual(report["project"], name)
        self.assertEqual(report["targets"][0]["output"], f"bin/host-Debug/lib/{name}.a")

    def test_doctor_checks_path_without_running_tools(self):
        self.write("src/main.c")
        missing = self.cli("doctor", status=1, path=self.tools)
        self.assertIn("missing from PATH", missing.stdout)
        tools = ("cmake.exe", "git.exe", "cl.exe") if os.name == "nt" else ("make", "cmake", "git", "cc")
        for name in tools:
            tool = self.tools / name
            tool.write_text("#!/bin/sh\necho called > called\n", encoding="ascii")
            tool.chmod(0o755)
        report = self.cli("doctor", path=self.tools)
        for name in tools:
            self.assertIn(f"{name}: found", report.stdout)
        self.assertFalse((self.root / "called").exists())

    def test_invalid_projects(self):
        self.assertIn("No build targets", self.cli("validate", status=1).stderr)
        self.write("src/main.c")
        for cfg in ("deps = [\n", "deps = [missing]\n", "deps = [demo:missing]\n"):
            with self.subTest(cfg=cfg):
                self.write("build.cfg", cfg)
                result = self.cli("inspect", "--json", status=1)
                self.assertEqual(result.stdout, "")
                self.assertTrue(result.stderr)
        self.write("build.cfg", "deps = [lib]\n")
        self.write("pkgs/lib/src/lib.c")
        self.write("pkgs/lib/build.cfg", "deps = [demo]\n")
        self.assertIn("cycle detected", self.cli("validate", status=1).stderr)

    def test_missing_external_output(self):
        self.write("build.cfg", 'uri = "https://example.invalid/lib-1.zip"\n\n[+tgt:core]\ncomp = "make"\n')
        target, = self.inspect()["targets"]
        self.assertIsNone(target["output"])
        self.assertIn("Missing output type for demo:core", self.cli("validate", status=1).stderr)

    def test_invalid_arguments(self):
        self.write("src/main.c")
        for args in (("unknown",), ("explain",), ("explain", "demo:missing"), ("targets", "--json"),
                     ("inspect", "--tree"), ("inspect", "-a", "x86 x64"), ("inspect", "-c"),
                     ("inspect", "-p", "missing")):
            with self.subTest(args=args):
                result = self.cli(*args, status=1)
                self.assertEqual(result.stdout, "")
                self.assertTrue(result.stderr)


@unittest.skipUnless(sys.platform == "linux", "Uses Make and Unix Makefiles")
class Compilation(CLI):
    def test_compile_commands(self):
        for generator in ("M", "C"):
            with self.subTest(generator=generator):
                project = self.root / generator
                database = project / "compile_commands.json"
                self.write(f"{generator}/include/value.h", "int value(void);\n")
                self.write(f"{generator}/src/sub/value.c", '#include "value.h"\nint value(void) { return 1; }\n')
                self.write(f"{generator}/src/windows/other.c", "#error wrong platform\n")
                self.write(f"{generator}/drivers/driver.c", "int driver(void) { return 0; }\n")
                self.write(f"{generator}/test/main.c", '#include "value.h"\nint main(void) { return value() != 1; }\n')
                args = ("-g", generator, "-p", generator, "-b", "tmp/generated", "-B", "out")
                self.cli(*args, "-S")
                self.assertFalse(database.exists())
                self.cli(*args)
                entries = json.loads(database.read_text())
                sources = []
                for entry in entries:
                    directory = Path(entry["directory"])
                    self.assertTrue(directory.is_absolute())
                    sources.append((directory / entry["file"]).resolve().relative_to(project.resolve()).as_posix())
                    args_cc = shlex.split(entry["command"])
                    self.assertIn("-c", args_cc)
                    self.assertTrue((directory / args_cc[args_cc.index("-o") + 1]).is_file())
                    subprocess.run([*args_cc, "-fsyntax-only"], cwd=directory, check=True, capture_output=True)
                self.assertCountEqual(sources, ["src/sub/value.c", "drivers/driver.c", "test/main.c"])
                database.unlink()
                self.cli(*args, "-C")
                self.assertEqual(json.loads(database.read_text()), entries)
                (project / "drivers/driver.c").unlink()
                self.write(f"{generator}/drivers/new.c", "int newer(void) { return 2; }\n")
                self.cli(*args)
                files = [Path(e["file"]).name for e in json.loads(database.read_text())]
                self.assertCountEqual(files, ["value.c", "new.c", "main.c"])

    def test_compile_commands_matrix(self):
        generators = [("M", "Unix Makefiles"), ("C", "Unix Makefiles")]
        if shutil.which("ninja"):
            generators.append(("C", "Ninja Multi-Config"))
        for generator, backend in generators:
            with self.subTest(generator=generator, backend=backend):
                name = generator + backend.replace(" ", "")
                self.write(f"{name}/src/lib.c", "int value(void) { return 1; }\n")
                self.cli("-g", generator, "-G", backend, "-p", name, "-a", "x64 host", "-c", "UBSan Debug")
                entries = json.loads((self.root / name / "compile_commands.json").read_text())
                commands = [shlex.split(e["command"]) for e in entries]
                self.assertEqual([("-m64" in c, "-fsanitize=undefined" in c) for c in commands],
                                 [(True, True), (True, False), (False, True), (False, False)])
                if backend == "Ninja Multi-Config":
                    self.cli("-C", "-g", generator, "-G", backend, "-p", name, "-c", "Release")
                    entries = json.loads((self.root / name / "compile_commands.json").read_text())
                    self.assertEqual(len(entries), 2)
                    self.assertTrue(all("-DNDEBUG" in shlex.split(e["command"]) for e in entries))

    def test_make_compile_commands_use_resolved_flags(self):
        source = self.write("src/a,b.c", "int value(void) { return 0; }\n")
        self.cli("-g", "M", "-S")
        database = self.root / "compile_commands.json"
        command = ["make", "-C", "tmp/build", r'CFLAGS=-Wall -DNAME=\"value\"', "all"]
        subprocess.run([*command, "--dry-run"], cwd=self.root, capture_output=True, check=True)
        self.assertFalse(database.exists())
        subprocess.run(command, cwd=self.root, capture_output=True, check=True)
        entry, = json.loads(database.read_text())
        self.assertEqual(Path(entry["file"]), source.resolve())
        self.assertIn('-DNAME="value"', shlex.split(entry["command"]))
        self.assertNotIn("-Wextra", entry["command"])

    def test_missing_launcher_arguments(self):
        result = self.cli("--run", status=1)
        self.assertIn("Missing executable or build output session", result.stderr)

    def test_invalid_configuration(self):
        self.write("build.cfg", "deps = [\n")
        for generator in ("M", "C"):
            with self.subTest(generator=generator):
                self.cli("-g", generator, "-S", status=1)
                self.assertFalse((self.root / "tmp/build/Makefile").exists())
                self.assertFalse((self.root / "tmp/build/CMakeLists.txt").exists())

    def test_incremental_rebuild(self):
        for generator in ("M", "C"):
            with self.subTest(generator=generator):
                self.write(f"{generator}/build.cfg")
                for version in ("first", "second"):
                    self.write(f"{generator}/src/main.c",
                               f'#include <stdio.h>\nint main(void) {{ puts("{version}"); return 0; }}\n')
                    self.cli("-p", generator, "-g", generator, "-O", "0")
                    exe = self.root / generator / "bin/host-Debug/bin" / generator
                    self.assertEqual(subprocess.check_output([exe], text=True).strip(), version)
                    for extension in ("gcno", "gcda"):
                        self.assertFalse(list((self.root / generator).rglob(f"*.{extension}")))

    @unittest.skipUnless(shutil.which("lcov") and shutil.which("genhtml"), "Requires LCOV")
    def test_coverage_build_is_separate_from_debug(self):
        for generator in ("M", "C"):
            with self.subTest(generator=generator):
                self.write(f"{generator}/build.cfg")
                self.write(f"{generator}/src/lib.c", "int value(void) { return 1; }\n")
                self.write(f"{generator}/test/main.c",
                           '#include <stdio.h>\nint value(void); int main(void) { puts("test ran"); return value() != 1; }\n')
                args = ("-p", generator, "-g", generator)
                project = self.root / generator
                debug = project / "bin/host-Debug/test" / generator
                coverage = project / "bin/host-Coverage/test" / generator
                report = project / "tmp/report/cov"
                tools = project / "tools"
                path = str(tools) + os.pathsep + os.environ["PATH"]
                viewer = self.write(f"{generator}/tools/open", '#!/bin/sh\necho "$1" > "$0.log"\n')
                viewer.chmod(0o755)
                result = self.cli(*args, "-t", "cov", path=path)
                self.assertFalse(debug.exists())
                self.assertTrue(coverage.is_file())
                self.assertTrue((report / "index.html").is_file())
                self.assertFalse((tools / "open.log").exists())
                database = project / "compile_commands.json"
                entries = json.loads(database.read_text())
                self.assertEqual(len(entries), 2)
                self.assertTrue(all("Coverage" in e["output"] or "Coverage" in e["directory"] for e in entries))
                self.assertIn("Lines:", result.stdout)
                self.assertIn("Functions:", result.stdout)
                self.assertNotIn("Branches:", result.stdout)
                self.assertIn(f"Report: {report.resolve()}/index.html", result.stdout)
                trace = (report / "lcov.info").read_text()
                self.assertIn("/src/lib.c", trace)
                self.assertNotIn("/test/main.c", trace)

                built = coverage.stat().st_mtime_ns
                result = self.cli(*args, "-C", "-t", "cov", "-O", "1", path=path)
                self.assertEqual(result.stdout.splitlines().count("test ran"), 1)
                self.assertEqual(coverage.stat().st_mtime_ns, built)
                self.assertIn("DA:1,1", (report / "lcov.info").read_text().splitlines())
                self.assertEqual((tools / "open.log").read_text().strip(), str(report.resolve() / "index.html"))

                result = self.cli(*args, "-t", "all test cov")
                self.assertEqual(result.stdout.splitlines().count("test ran"), 2)
                entries = json.loads(database.read_text())
                self.assertEqual(len(entries), 2)
                self.assertTrue(all("Debug" in e["output"] or "Debug" in e["directory"] for e in entries))
                self.assertTrue(debug.is_file())
                self.assertTrue(coverage.is_file())
                previous = (report / "lcov.info").read_bytes()
                for tool in ("lcov", "genhtml"):
                    with self.subTest(tool=tool):
                        broken = self.write(f"{generator}/tools/{tool}", """#!/bin/sh
if [ "$1" = --version ]; then echo "LCOV version 2.0"; exit 0; fi
exit 1
""")
                        broken.chmod(0o755)
                        self.cli(*args, "-C", "-t", "cov", path=path, status=1)
                        self.assertEqual((report / "lcov.info").read_bytes(), previous)
                        broken.unlink()

                self.write(f"{generator}/test/main.c", "int main(void) { return 1; }\n")
                self.cli(*args, "-C", "-t", "cov", status=1)
                self.assertEqual((report / "lcov.info").read_bytes(), previous)
                self.assertTrue((report / "index.html").is_file())

    @unittest.skipUnless(shutil.which("lcov") and shutil.which("genhtml"), "Requires LCOV")
    def test_branch_coverage(self):
        for generator in ("M", "C"):
            with self.subTest(generator=generator):
                self.write(f"{generator}/src/first.c", "int first(int x) { if (x) return 1; return 0; }\n")
                self.write(f"{generator}/src/second.c", "int second(int x) { if (x) return 1; return 0; }\n")
                self.write(f"{generator}/test/main.c", """int first(int);
int second(int);
int main(void) { return first(0) || !first(1) || second(0); }
""")
                result = self.cli("-p", generator, "-g", generator, "-t", "cov")
                self.assertIn("  Branches:  75.0% (3/4)", result.stdout.splitlines())
                report = self.root / generator / "tmp/report/cov"
                trace = (report / "lcov.info").read_text().splitlines()
                self.assertEqual(trace.count("BRF:2"), 2)
                self.assertIn("BRH:2", trace)
                self.assertIn("BRH:1", trace)
                self.assertIn("Branches", (report / "index.html").read_text())

    def test_make_rebuild_after_instrumentation_changes(self):
        self.write("src/main.c", "int main(void) { return 0; }\n")
        self.cli("-g", "M", "-S")
        exe = self.root / "bin/host-Debug/bin/demo"
        profile = self.root / "bin/host-Debug/int/demo/src/main.gcda"
        env = os.environ.copy()
        env.pop("GCOV_PREFIX", None)
        env.pop("GCOV_PREFIX_STRIP", None)
        subprocess.run(["make", "-C", "tmp/build", "CFLAGS_COV_Debug=-coverage", "LDFLAGS_Debug=-coverage"],
                       cwd=self.root, capture_output=True, check=True)
        subprocess.run([exe], check=True, env=env)
        self.assertTrue(profile.is_file())
        profile.unlink()
        self.cli("-C", "-g", "M")
        subprocess.run([exe], check=True, env=env)
        self.assertFalse(profile.exists())

    def test_make_rebuild_invalidates_only_recompiled_profiles(self):
        self.write("src/main.c", "int value(void); int main(void) { return value(); }\n")
        self.write("src/value.c", "int value(void) { return 0; }\n")
        args = ("-g", "M", "-c", "Coverage")
        self.cli(*args)
        output = self.root / "bin/host-Coverage"
        exe = output / "bin/demo"
        objects = output / "int/demo/src"
        main = objects / "main.gcda"
        value = objects / "value.gcda"
        env = os.environ.copy()
        env.pop("GCOV_PREFIX", None)
        env.pop("GCOV_PREFIX_STRIP", None)
        subprocess.run([exe], check=True, env=env)
        original = main.read_bytes()
        self.assertTrue(value.is_file())
        self.cli("-C", *args)
        self.assertEqual(main.read_bytes(), original)
        self.assertTrue(value.is_file())

        self.write("src/value.c", "#error failed_rebuild\n")
        self.cli("-C", *args, status=1)
        self.assertTrue(value.is_file())
        self.write("src/value.c", "int changed(void) { return 0; } int value(void) { return changed(); }\n")
        self.cli("-C", *args)
        self.assertFalse(value.exists())
        self.assertEqual(main.read_bytes(), original)
        result = subprocess.run([exe], capture_output=True, check=True, env=env)
        self.assertEqual(result.stderr, b"")
        self.assertTrue(value.is_file())

    def test_compile_diagnostic(self):
        self.write("src/main.c", "#error compilation_failed\n")
        self.cli("-S", "-g", "M")
        result = self.cli("-C", "-g", "M", status=1)
        self.assertIn("compilation_failed", result.stdout + result.stderr)
        self.assertIn("Full log:", result.stderr)

    @unittest.skipUnless(shutil.which("ninja"), "Requires Ninja")
    def test_ninja_failure_context(self):
        self.write("src/main.c", "#error ninja_failure\n")
        result = self.cli("-g", "C", "-G", "Ninja", "-O", "0", status=1)
        self.assertIn("FAILED:", result.stderr)
        self.assertIn("ninja_failure", result.stderr)

    def test_multiple_configurations_run_tests(self):
        for generator in ("M", "C"):
            with self.subTest(generator=generator):
                self.write(f"{generator}/test/main.c", '#include <stdio.h>\nint main(void) { puts("test executed"); return 0; }\n')
                result = self.cli("-p", generator, "-g", generator, "-c", "Debug Release", "-t", "all test", "-O", "0")
                self.assertEqual(result.stdout.splitlines().count("test executed"), 2)

    def test_make_coverage_isolates_test_from_launcher(self):
        self.write("test/main.c", """#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
    const char *prefix = getenv("GCOV_PREFIX");
    const char *strip = getenv("GCOV_PREFIX_STRIP");
    if (!prefix || !strip || strcmp(strip, "0")) return 1;
    printf("test profile: %s\\n", prefix);
    return 0;
}
""")
        launcher = self.write("launcher", """#!/bin/sh
[ "$1" = --run ] || exit 1
echo "launcher profile: $GCOV_PREFIX"
shift
exec "$@"
""")
        launcher.chmod(0o755)
        self.cli("-g", "M", "-S")
        profile = self.root / "bin/host-Coverage/int/demo/cov"
        for use_launcher in (False, True):
            with self.subTest(launcher=use_launcher):
                env = dict(os.environ, GCOV_PREFIX="parent", GCOV_PREFIX_STRIP="1",
                           CBUILD_LAUNCHER=str(launcher) if use_launcher else "")
                result = subprocess.run(
                    ["make", "-C", "tmp/build", "cov", "OPEN=0"], cwd=self.root, env=env,
                    capture_output=True, text=True, timeout=60
                )
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn(f"test profile: {profile}", result.stdout.splitlines())
                if use_launcher:
                    self.assertIn("launcher profile: parent", result.stdout.splitlines())

    def test_missing_build_directory(self):
        result = self.cli("-g", "M", "-C", "-b", "absent", status=1)
        self.assertIn("absent", result.stderr)
        self.assertIn("Full log:", result.stderr)

    def test_log_directory_conflict(self):
        self.write("tmp", "keep me")
        result = self.cli("-S", status=1)
        self.assertIn("Cannot create the build log directory", result.stderr)
        self.assertEqual((self.root / "tmp").read_text(), "keep me")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("Usage: python3 scripts/test-cli.py <build-executable> [test-name]")
    BUILD = Path(sys.argv.pop(1)).resolve(strict=True)
    unittest.main()
