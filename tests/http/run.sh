#!/bin/bash
set -eu

cd -- "$(dirname -- "$0")/../.."
valid=(fixtures/http/valid/*.http)
invalid=(fixtures/http/invalid/*.http)
incomplete=(fixtures/http/incomplete/*.http)
policy=(fixtures/http/policy/*.http)
unsupported=(fixtures/http/unsupported/*.http)
streams=(fixtures/http/streams/*.http)

for fixtures in "${valid[@]}" "${invalid[@]}" "${incomplete[@]}" "${policy[@]}" "${unsupported[@]}" "${streams[@]}"; do
    if [[ ! -f "$fixtures" ]]; then
        echo "Missing HTTP fixtures under fixtures/http" >&2
        exit 1
    fi
done

build_dir=$(mktemp -d "${TMPDIR:-/tmp}/webserv-tests.XXXXXX")
trap 'rm -rf -- "$build_dir"' EXIT
cp Makefile "$build_dir/"
cp -R inc "$build_dir/"
cp -R src tests "$build_dir/"
make -C "$build_dir" webserv-http-test
"$build_dir/webserv-http-test" \
    "${valid[@]}" \
    "${streams[@]}" \
    "${policy[@]}" \
    "${unsupported[@]}" \
    "${invalid[@]}" \
    "${incomplete[@]}"
