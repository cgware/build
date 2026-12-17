#!/bin/sh
set -efu

usage() {
	echo "Usage: $0 <executable> <make|cmake|ninja|ninja-multi> <architectures> [example]" >&2
	echo "Set TEST_JOBS to limit parallel examples (default: up to 4), TEST_QUICK=1 for Debug only." >&2
	exit 1
}

case "$#" in
	3) ;;
	4) [ -n "$4" ] || usage ;;
	*) usage ;;
esac
tool=$1
generator=$2
archs=$3
example=${4-}
manifest="$(dirname "$0")/examples.tsv"

if [ ! -f "$tool" ] || [ ! -x "$tool" ]; then
	echo "Build executable not found: $tool" >&2
	exit 1
fi
case "$generator" in
	make) set -- -g M ;;
	cmake) set -- -g C -G "Unix Makefiles" ;;
	ninja) set -- -g C -G Ninja ;;
	ninja-multi) set -- -g C -G "Ninja Multi-Config" ;;
	*) usage ;;
esac
case "$archs" in
	*[![:space:]]*) ;;
	*) usage ;;
esac
for arch in $archs; do
	case "$arch" in
		host|x86|x64) ;;
		*) usage ;;
	esac
done
case "${TEST_QUICK:-0}" in
	0) configs="Debug Release" ;;
	1) configs=Debug ;;
	*) echo "TEST_QUICK must be 0 or 1" >&2; exit 1 ;;
esac

if [ -z "$example" ]; then
	jobs=${TEST_JOBS-}
	if [ -z "$jobs" ]; then
		jobs=$(nproc 2>/dev/null || echo 1)
		[ "$jobs" -le 4 ] || jobs=4
	fi
	case "$jobs" in
		0*|*[!0-9]*) echo "TEST_JOBS must be a positive integer" >&2; exit 1 ;;
	esac

	if [ "$jobs" -gt 1 ]; then
		export CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-1}"
	fi

	examples=$(awk -F '\t' 'NR > 1 && $2 != "-" { print $1 }' "$manifest")
	[ -n "$examples" ] || exit 1
	printf '%s\n' "$examples" | xargs -n 1 -P "$jobs" sh "$0" "$tool" "$generator" "$archs"
	exit 0
fi

targets=$(awk -F '\t' -v name="$example" '$1 == name && NR > 1 && $2 != "-" { print $2 }' "$manifest")
[ -n "$targets" ] || { echo "Unknown example: $example" >&2; exit 1; }
dir="./examples/$example"
[ -d "$dir" ] || { echo "Example directory not found: $dir" >&2; exit 1; }

clean() {
	rm -rf "${dir:?}/bin" "$dir/build" "$dir/tmp"
}

fail() {
	printf '%-18s %-11s FAIL\n%s\n%s\n' "$example" "$generator" "$1" "$out" >&2
	exit 1
}

clean
if ! out=$("$tool" -p "$dir" "$@" -a "$archs" -c "$configs" -t "all test cov" -O 0 2>&1); then
	fail "Build failed"
fi
for arch in $archs; do
	for config in $configs; do
		for target in $targets; do
			path="$dir/bin/$arch-$config/$target"
			[ -f "$path" ] || fail "Target not found: $path"
		done
	done
done
clean
rm -f "$dir/compile_commands.json"
printf '%-18s %-11s PASS\n' "$example" "$generator"
