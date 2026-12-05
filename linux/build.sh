#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/.." && pwd)"
build_dir="${BUILD_DIR:-$script_dir/build}"
clean=1
run_tests=1
static_stdlib="${PSTEROID5_STATIC_STDLIB:-OFF}"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --incremental) clean=0; shift ;;
        --no-tests) run_tests=0; shift ;;
        --static-stdlib) static_stdlib=ON; shift ;;
        --build-dir) build_dir="$2"; shift 2 ;;
        -h|--help)
            cat <<EOF
Usage: $0 [--incremental] [--no-tests] [--static-stdlib] [--build-dir DIR]
Builds PSteroid5 for Linux using CMake + Ninja and runs the portable host tests.
EOF
            exit 0
            ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
done

if (( clean )); then
    rm -rf "$build_dir"
fi

cmake -S "$script_dir" -B "$build_dir" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DPSTEROID5_STATIC_STDLIB="$static_stdlib"

cmake --build "$build_dir" --parallel

if (( ! run_tests )); then
    echo "Build complete (tests skipped): $build_dir/psteroid5"
    exit 0
fi

echo "==> Running host tests"
"$build_dir/test_core"
"$build_dir/test_space"
"$build_dir/test_powerups"
"$build_dir/test_sound"
"$build_dir/test_editor"
"$build_dir/test_patterns"

# Network tests against the Python HTTP + self-signed HTTPS loopback fixtures
tmp_dir="$(mktemp -d "${TMPDIR:-/tmp}/psteroid5-tests.XXXXXX")"
fixture_pid=""
fixture_tls_pid=""
cleanup() {
    [[ -n "$fixture_pid" ]] && kill "$fixture_pid" 2>/dev/null || true
    [[ -n "$fixture_tls_pid" ]] && kill "$fixture_tls_pid" 2>/dev/null || true
    rm -rf "$tmp_dir"
}
trap cleanup EXIT

openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -days 2 \
    -subj /CN=localhost -addext subjectAltName=DNS:localhost \
    -keyout "$tmp_dir/fixture.key" -out "$tmp_dir/fixture.crt" 2>/dev/null

python3 "$repo_root/ps5/fixture_server.py" > "$tmp_dir/http.port" &
fixture_pid=$!
python3 "$repo_root/ps5/fixture_server.py" "$tmp_dir/fixture.crt" "$tmp_dir/fixture.key" > "$tmp_dir/https.port" &
fixture_tls_pid=$!

for _ in $(seq 1 50); do
    [[ -s "$tmp_dir/http.port" && -s "$tmp_dir/https.port" ]] && break
    sleep 0.1
done
if [[ ! -s "$tmp_dir/http.port" || ! -s "$tmp_dir/https.port" ]]; then
    echo "Fixture servers did not start" >&2
    exit 1
fi

http_port="$(tr -d '\r\n' < "$tmp_dir/http.port")"
https_port="$(tr -d '\r\n' < "$tmp_dir/https.port")"
PSTEROIDS_LIVE="${PSTEROIDS_LIVE:-}" "$build_dir/test_net" "$http_port" "$https_port"
"$build_dir/test_sio"
"$build_dir/test_mmo" "$repo_root/ps5/testdata/world_vectors.json"

echo "==> All host tests passed"
echo "==> Binary: $build_dir/psteroid5"
