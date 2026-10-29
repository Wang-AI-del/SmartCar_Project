<#
    make_release.ps1
    Build a submission-ready copy of the project (Core/ Drivers/ UserCode/ MDK-ARM/ + .ioc)
    and zip it. Generated build artifacts are stripped, so the zip opens and builds on a
    clean machine.

    Usage (from the repo root):
        pwsh -NoProfile -ExecutionPolicy Bypass -File tools\make_release.ps1

    Optional:
        -Root <dir>    repo root (default: parent of this script)
        -OutDir <dir>  output folder (default: <root>\release)
#>
[CmdletBinding()]
param(
    [string]$Root   = "",
    [string]$OutDir = ""
)

$ErrorActionPreference = "Stop"

if (-not $Root) {
    if ($PSScriptRoot) { $Root = Split-Path -Parent $PSScriptRoot }
    else { $Root = (Get-Location).Path }
}

if (-not $OutDir) { $OutDir = Join-Path $Root "release" }
$stamp  = Get-Date -Format "yyyyMMdd_HHmm"
$stage  = Join-Path $OutDir "SmartCar_Project"
$zip    = Join-Path $OutDir ("SmartCar_Project_{0}.zip" -f $stamp)

if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage -Force | Out-Null

$copyDirs  = @("Core", "Drivers", "UserCode", "MDK-ARM", "tools")
$copyFiles = @("SmartCar_Project.ioc", "READ.md", "Hardware_Pinout.md")

# build artifacts / IDE private state that must never ship
$skipExt  = @(".o", ".d", ".crf", ".axf", ".hex", ".map", ".dep", ".lnp", ".sct",
              ".htm", ".lst", ".bak", ".iex", ".build_log", ".zip")
$skipDirs = @("\Objects\", "\Listings\", "\release\", "\.git\")

function Test-Skip([System.IO.FileInfo]$f) {
    $rel = $f.FullName
    foreach ($d in $skipDirs) { if ($rel.Contains($d)) { return $true } }
    if ($f.Name -like "*.uvguix.*") { return $true }
    if ($skipExt -contains $f.Extension.ToLower()) { return $true }
    return $false
}

$copied = 0
foreach ($d in $copyDirs) {
    $src = Join-Path $Root $d
    if (-not (Test-Path $src)) { Write-Host "  [skip] $d (not found)" -ForegroundColor DarkYellow; continue }
    Get-ChildItem $src -Recurse -File | Where-Object { -not (Test-Skip $_) } | ForEach-Object {
        $rel  = $_.FullName.Substring($Root.Length).TrimStart('\')
        $dest = Join-Path $stage $rel
        $dd   = Split-Path -Parent $dest
        if (-not (Test-Path $dd)) { New-Item -ItemType Directory -Path $dd -Force | Out-Null }
        Copy-Item $_.FullName $dest -Force
        $copied++
    }
}
foreach ($f in $copyFiles) {
    $p = Join-Path $Root $f
    if (Test-Path $p) { Copy-Item $p (Join-Path $stage $f) -Force; $copied++ }
}

# --- sanity checks -------------------------------------------------------
$must = @(
    "MDK-ARM\SmartCar_Project.uvprojx",
    "Core\Src\main.c",
    "Core\Inc\main.h",
    "UserCode\Motor\motor.c",
    "SmartCar_Project.ioc"
)
$missing = @()
foreach ($m in $must) { if (-not (Test-Path (Join-Path $stage $m))) { $missing += $m } }
if ($missing.Count -gt 0) {
    Write-Host "WARNING - missing from the package:" -ForegroundColor Red
    $missing | ForEach-Object { Write-Host "    $_" -ForegroundColor Red }
} else {
    Write-Host "Sanity check : OK (project file, main.c, UserCode, .ioc all present)" -ForegroundColor Green
}

$badPath = $Root -match '[^\x00-\x7F]|\s'
if ($badPath) {
    Write-Host "WARNING - repo path contains non-ASCII or spaces; Keil may fail to build." -ForegroundColor Red
    Write-Host "          $Root" -ForegroundColor Red
}

# --- zip -----------------------------------------------------------------
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path $stage -DestinationPath $zip -CompressionLevel Optimal
$mb = [math]::Round((Get-Item $zip).Length / 1MB, 2)

Write-Host ""
Write-Host ("Packed {0} files -> {1} ({2} MB)" -f $copied, $zip, $mb) -ForegroundColor Cyan
Write-Host ""
Write-Host "Next steps (do this once, before 11/06):" -ForegroundColor Yellow
Write-Host "  1. Extract to a clean path WITHOUT Chinese characters or spaces, e.g. D:\rel_test"
Write-Host "  2. Open MDK-ARM\SmartCar_Project.uvprojx, press Rebuild (F7)"
Write-Host "  3. Expect 0 Error(s); then download to the board once"
Write-Host "  4. Delete $stage if you only want the zip"
