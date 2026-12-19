#requires -Version 7.0
<#
.SYNOPSIS
  构建 → 运行 P1–P8 基准 → 生成 docs/03-性能数据.md。
#>
param(
    [ValidateSet("Debug", "Release", "RelWithDebInfo")]
    [string]$Config = "Release",
    [string]$QtDir = "",
    [string]$BuildDir = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $BuildDir) { $BuildDir = Join-Path $root "build" }

& (Join-Path $PSScriptRoot "build.ps1") -Config $Config -QtDir $QtDir -BuildDir $BuildDir
if ($LASTEXITCODE -ne 0) { throw "构建失败" }

$qtCandidates = @(
    @($QtDir, $env:QUILLPAD_QT_DIR,
        "E:\A_MyTasks\手写输入法\_deps\Qt\5.15.2\msvc2019_64",
        "C:\Qt\5.15.2\msvc2019_64") |
        Where-Object { $_ -and (Test-Path (Join-Path $_ "bin\Qt5Core.dll")) }
)
$qtBin = if ($qtCandidates.Count -gt 0) { (Resolve-Path (Join-Path $qtCandidates[0] "bin")).Path } else { "" }
if ($qtBin) { $env:PATH = "$qtBin;$env:PATH" }

$bench = Join-Path $BuildDir "bin\quillpad_bench.exe"
$app = Join-Path $BuildDir "bin\QuillPad.exe"
$out = Join-Path $root "docs\03-性能数据.md"
New-Item -ItemType Directory -Force (Split-Path $out -Parent) | Out-Null

& $bench --out $out --app $app
if ($LASTEXITCODE -ne 0) { throw "基准运行失败（exit $LASTEXITCODE）" }
Write-Host "性能报告：$out" -ForegroundColor Green
