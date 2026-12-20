#!/usr/bin/env bash
set -euo pipefail

full=false
skip_api=false
bind="127.0.0.1"
port="8000"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --full)
            full=true
            shift
            ;;
        --skip-api)
            skip_api=true
            shift
            ;;
        --bind)
            bind="$2"
            shift 2
            ;;
        --port)
            port="$2"
            shift 2
            ;;
        -h|--help)
            echo "Usage: $0 [--full] [--skip-api] [--bind 127.0.0.1] [--port 8000]"
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            exit 1
            ;;
    esac
done

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$repo_root"

if [[ "$full" == "true" ]]; then
    build_args=()
    if [[ "$skip_api" == "true" ]]; then
        build_args+=("--skip-api")
    fi
    bash "$repo_root/tools/docs/build.sh" "${build_args[@]}"

    echo "==> Serving full combined site (including /api/) at http://${bind}:${port}/"
    echo "    Press Ctrl+C to stop."
    if command -v python3 >/dev/null 2>&1; then
        python3 -m http.server "$port" --bind "$bind" --directory "$repo_root/site"
    elif command -v python >/dev/null 2>&1; then
        python -m http.server "$port" --bind "$bind" --directory "$repo_root/site"
    elif command -v uv >/dev/null 2>&1; then
        uv run --no-project python -m http.server "$port" --bind "$bind" --directory "$repo_root/site"
    else
        echo "Error: Neither 'python3', 'python', nor 'uv' was found on PATH." >&2
        exit 1
    fi
else
    echo "==> Starting Zensical live-reload server at http://${bind}:${port}/"
    echo "    Tip: Run './tools/docs/serve.sh --full' to build and preview the combined site including /api/."
    addr="${bind}:${port}"
    if command -v uv >/dev/null 2>&1; then
        uv run --no-project --with-requirements docs/requirements.txt zensical serve --dev-addr "$addr"
    elif command -v zensical >/dev/null 2>&1; then
        zensical serve --dev-addr "$addr"
    else
        echo "Error: Neither 'uv' nor 'zensical' was found on PATH." >&2
        exit 1
    fi
fi
