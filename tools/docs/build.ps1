[CmdletBinding()]
param(
    [switch]$SkipApi,
    [switch]$Strict
)

$ErrorActionPreference = "Stop"

$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")
Push-Location $repoRoot
try {
    Write-Host "==> Building Zensical documentation site..."
    if (Get-Command uv -ErrorAction SilentlyContinue) {
        & uv run --no-project --with-requirements docs/requirements.txt zensical build --clean
    } elseif (Get-Command zensical -ErrorAction SilentlyContinue) {
        & zensical build --clean
    } else {
        throw "Neither 'uv' nor 'zensical' was found on PATH. Install uv (https://docs.astral.sh/uv/) or zensical."
    }
    if ($LASTEXITCODE -ne 0) {
        throw "Zensical build failed with exit code $LASTEXITCODE."
    }

    if (-not $SkipApi) {
        if (-not (Get-Command doxygen -ErrorAction SilentlyContinue)) {
            throw "'doxygen' was not found on PATH. Install Doxygen or pass -SkipApi to build Markdown docs only."
        }

        Write-Host "==> Generating Doxygen API reference (site/api)..."
        New-Item -ItemType Directory -Force -Path (Join-Path $repoRoot "site\api") | Out-Null

        $doxyLines = [System.Collections.Generic.List[string]]::new()
        $doxyLines.Add((Get-Content -Raw -Path (Join-Path $repoRoot "docs\doxygen\Doxyfile")))

        if (Get-Command dot -ErrorAction SilentlyContinue) {
            Write-Host "    Graphviz 'dot' detected; enabling SVG diagrams."
            $doxyLines.Add("HAVE_DOT = YES")
        }
        if ($Strict) {
            $doxyLines.Add("WARN_AS_ERROR = YES")
        }

        ($doxyLines -join "`n") | & doxygen -
        if ($LASTEXITCODE -ne 0) {
            throw "Doxygen failed with exit code $LASTEXITCODE."
        }
    } else {
        Write-Host "==> Skipping Doxygen API reference (-SkipApi)."
    }

    # Ensure GitHub Pages serves generated files verbatim (no Jekyll processing).
    New-Item -ItemType File -Force -Path (Join-Path $repoRoot "site\.nojekyll") | Out-Null

    if (-not (Test-Path (Join-Path $repoRoot "site\index.html"))) {
        throw "Expected output site\index.html was not generated."
    }
    if (-not $SkipApi -and -not (Test-Path (Join-Path $repoRoot "site\api\index.html"))) {
        throw "Expected output site\api\index.html was not generated."
    }

    Write-Host "==> Documentation build complete: $(Join-Path $repoRoot 'site')"
} finally {
    Pop-Location
}
