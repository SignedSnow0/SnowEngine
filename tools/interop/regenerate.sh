#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$repo_root"

dotnet tool restore
mkdir -p SnowEditor/src/Engine/Interop/Generated

# ClangSharpPInvokeGenerator does not expand @response files itself, so forward
# the options from ClangSharp.rsp as ordinary arguments.
rsp_args=()
while IFS= read -r line; do
    line="${line#"${line%%[![:space:]]*}"}"
    line="${line%"${line##*[![:space:]]}"}"
    if [[ -n "$line" && "$line" != \#* ]]; then
        read -r -a tokens <<< "$line"
        rsp_args+=("${tokens[@]}")
    fi
done < tools/interop/ClangSharp.rsp

dotnet tool run ClangSharpPInvokeGenerator -- "${rsp_args[@]}"
echo "Regenerated SnowEditor/src/Engine/Interop/Generated/SnowEngine.Generated.cs"
