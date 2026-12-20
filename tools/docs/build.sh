#!/usr/bin/env bash
set -euo pipefail

skip_api=false
strict=false

while [[ $# -gt 0 ]]; do
    case "$1" in
        --skip-api)
            skip_api=true
            shift
            ;;
        --strict)
            strict=true
            shift
            ;;
        -h|--help)
            echo "Usage: $0 [--skip-api] [--strict]"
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

echo "==> Building Zensical documentation site..."
if command -v uv >/dev/null 2>&1; then
    uv run --no-project --with-requirements docs/requirements.txt zensical build --clean
elif command -v zensical >/dev/null 2>&1; then
    zensical build --clean
else
    echo "Error: Neither 'uv' nor 'zensical' was found on PATH." >&2
    exit 1
fi

if [[ "$skip_api" == "false" ]]; then
    if ! command -v doxygen >/dev/null 2>&1; then
        echo "Error: 'doxygen' was not found on PATH. Install Doxygen or pass --skip-api." >&2
        exit 1
    fi

    echo "==> Generating Doxygen API reference (site/api)..."
    mkdir -p site/api

    {
        cat docs/doxygen/Doxyfile
        echo ""
        if command -v dot >/dev/null 2>&1; then
            echo "    Graphviz 'dot' detected; enabling SVG diagrams." >&2
            echo "HAVE_DOT = YES"
        fi
        if [[ "$strict" == "true" ]]; then
            echo "WARN_AS_ERROR = YES"
        fi
    } | doxygen -
else
    echo "==> Skipping Doxygen API reference (--skip-api)."
fi

touch site/.nojekyll

if [[ ! -f site/index.html ]]; then
    echo "Error: Expected output site/index.html was not generated." >&2
    exit 1
fi
if [[ "$skip_api" == "false" && ! -f site/api/index.html ]]; then
    echo "Error: Expected output site/api/index.html was not generated." >&2
    exit 1
fi

echo "==> Documentation build complete: $repo_root/site"
