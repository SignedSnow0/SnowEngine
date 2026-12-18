$ErrorActionPreference = "Stop"

$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")
Set-Location $repoRoot

dotnet tool restore
$outDir = Join-Path $repoRoot "SnowEditor\src\Engine\Interop\Generated"
New-Item -ItemType Directory -Force $outDir | Out-Null

$rspArgs = Get-Content (Join-Path $repoRoot "tools\interop\ClangSharp.rsp") |
    ForEach-Object { $_.Trim() } |
    Where-Object { $_ -and -not $_.StartsWith("#") } |
    ForEach-Object { $_ -split '\s+' }

dotnet tool run ClangSharpPInvokeGenerator -- @rspArgs
if ($LASTEXITCODE -ne 0) {
    throw "ClangSharpPInvokeGenerator failed with exit code $LASTEXITCODE"
}
Write-Host "Regenerated SnowEditor/src/Engine/Interop/Generated/SnowEngine.Generated.cs"
