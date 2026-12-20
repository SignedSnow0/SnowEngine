[CmdletBinding()]
param(
    [switch]$Full,
    [switch]$SkipApi,
    [string]$Bind = "127.0.0.1",
    [int]$Port = 8000
)

$ErrorActionPreference = "Stop"

$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")
Push-Location $repoRoot
try {
    if ($Full) {
        $buildArgs = @{}
        if ($SkipApi) { $buildArgs["SkipApi"] = $true }
        & (Join-Path $PSScriptRoot "build.ps1") @buildArgs

        Write-Host "==> Serving full combined site (including /api/) at http://${Bind}:${Port}/"
        Write-Host "    Press Ctrl+C to stop."
        if (Get-Command python -ErrorAction SilentlyContinue) {
            & python -m http.server $Port --bind $Bind --directory (Join-Path $repoRoot "site")
        } elseif (Get-Command uv -ErrorAction SilentlyContinue) {
            & uv run --no-project python -m http.server $Port --bind $Bind --directory (Join-Path $repoRoot "site")
        } else {
            throw "Neither 'python' nor 'uv' was found on PATH to serve the built site."
        }
    } else {
        Write-Host "==> Starting Zensical live-reload server at http://${Bind}:${Port}/"
        Write-Host "    Tip: Run '.\tools\docs\serve.ps1 -Full' to build and preview the combined site including /api/."
        $addr = "${Bind}:${Port}"
        if (Get-Command uv -ErrorAction SilentlyContinue) {
            & uv run --no-project --with-requirements docs/requirements.txt zensical serve --dev-addr $addr
        } elseif (Get-Command zensical -ErrorAction SilentlyContinue) {
            & zensical serve --dev-addr $addr
        } else {
            throw "Neither 'uv' nor 'zensical' was found on PATH. Install uv (https://docs.astral.sh/uv/) or zensical."
        }
    }
} finally {
    Pop-Location
}
