#!/bin/sh

usage() {
	echo "Usage: $0 <arch> <config> [example]" >&2
	echo "Set TEST_JOBS to limit the number of examples run in parallel (default: up to 4)." >&2
	echo "Set TEST_QUICK=1 to build examples for host Debug only." >&2
	exit 1
}

if [ "$#" -ne 2 ] && [ "$#" -ne 3 ]; then
	usage
fi

arch="$1"
config="$2"
example=${3-}

archs="host x64 x86"
configs="Debug Release"
case "${TEST_QUICK:-0}" in
	0) ;;
	1) archs=host; configs=Debug ;;
	*) echo "TEST_QUICK must be 0 or 1" >&2; exit 1 ;;
esac

ret=0

run() {
	proj=$1
	targets=$2
	name=$3
	gen=$4

	dir="./examples/$proj"
	bin="$dir/bin"
	tmp="$dir/tmp"
	build="$dir/build"

	rm -rf "$bin" "$build" "$tmp"

	if ! out="$(./bin/"$arch"-"$config"/bin/build -p "$dir" -g "$gen" -a "$archs" -c "$configs" -t "all test cov" -O 0 2>&1)"; then
		printf "%-18s %-5s \033[0;31mFAIL\033[0m\nbuild: Failed to build %s\n%s\n" "$proj" "$name" "$name" "$out"
		ret=1
		return
	fi

	for a in $archs; do
		for c in $configs; do
			for t in $targets; do
				if [ ! -f "$dir/bin/$a-$c/$t" ]; then
					printf "%-18s %-5s \033[0;31mFAIL\033[0m\nTarget not found: %s\n%s\n" "$proj" "$name" "$a-$c/$t" "$out"
					ret=1
					return
				fi
			done
		done
	done

	printf "%-18s %-5s \033[0;32mPASS\033[0m\n" "$proj" "$name"
	rm -rf "$bin" "$build" "$tmp"
}

gen() {
	if [ -z "$example" ]; then
		printf '%s\n' "$1"
	elif [ "$1" = "$example" ]; then
		run "$@" Make M
		run "$@" CMake C
		exit "$ret"
	fi
}

examples() {
	# Start the external configure/build jobs early so they overlap other examples.
	gen 17_hello "exe/bin/hello"
	gen 18_hello_deps "ext/hello/bin/hello"
	gen 00_exe "bin/00_exe"
	gen 01_lib "lib/01_lib.a"
	gen 02_test "test/02_test"
	gen 03_lib_test "lib/03_lib_test.a test/03_lib_test ../../tmp/report/cov/index.html"
	gen 04_drv_test "test/04_drv_test ../../tmp/report/cov/index.html"
	gen 05_drv_exe "bin/05_drv_exe"
	gen 06_lib_drv_test "lib/06_lib_drv_test.a test/06_lib_drv_test ../../tmp/report/cov/index.html"
	gen 07_multi "bin/a bin/b"
	gen 08_rdepends_lib "lib/base.a lib/lib1.a lib/lib2.a bin/exe"
	gen 09_rdepends_drv "lib/base.a bin/exe"
	gen 10_exe_dep_lib_drv "lib/lib.a bin/exe"
	gen 11_exe_drv_lib "bin/exe"
	gen 12_extern "lib/cbase.a"
	gen 13_zip "../../tmp/dl/cbase-cef9bd84547f055b91d7dd80ad9b6a769e6c99a8.zip ext/cbase/cbase.a bin/exe"
	gen 14_tar_gz "../../tmp/dl/cbase-cef9bd84547f055b91d7dd80ad9b6a769e6c99a8.tar.gz libs/cbase.a bin/exe"
	gen 15_platform "bin/15_platform"
	gen 16_example "bin/16_example_example"
	gen 20_local_extern "lib/base.a bin/20_local_extern"
}

if [ "$#" -eq 3 ]; then
	[ -n "$example" ] || usage
	examples
	echo "Unknown example: $example" >&2
	exit 1
fi

jobs=${TEST_JOBS-}
if [ -z "$jobs" ]; then
	jobs=$(nproc 2>/dev/null || echo 1)
	[ "$jobs" -le 4 ] || jobs=4
fi
case "$jobs" in
	0*|*[!0-9]*) echo "TEST_JOBS must be a positive integer" >&2; exit 1 ;;
esac

examples | xargs -n 1 -P "$jobs" sh "$0" "$arch" "$config" || exit 1
