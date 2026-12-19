#requires -Version 7.0
<#
.SYNOPSIS
  构建并运行全部 QtTest 用例（CTest）。
#>
param(
    [ValidateSet("Debug", "Release", "RelWithDebInfo")]
    [string]$Config = "Release",
    [string]$QtDir = "",
    [string]$BuildDir = "",
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $BuildDir) { $BuildDir = Join-Path $root "build" }

& (Join-Path $PSScriptRoot "build.ps1") -Config $Config -QtDir $QtDir -BuildDir $BuildDir -Clean:$Clean
if ($LASTEXITCODE -ne 0) { throw "构建失败" }

# 复用 build.ps1 的探测结果：重新导入 vcvars 不必要，ctest 只需 Qt DLL 在 PATH。
$qtCandidates = @(
    @($QtDir, $env:QUILLPAD_QT_DIR,
        "E:\A_MyTasks\手写输入法\_deps\Qt\5.15.2\msvc2019_64",
        "C:\Qt\5.15.2\msvc2019_64") |
        Where-Object { $_ -and (Test-Path (Join-Path $_ "bin\Qt5Core.dll")) }
)
$qtBin = if ($qtCandidates.Count -gt 0) { (Resolve-Path (Join-Path $qtCandidates[0] "bin")).Path } else { "" }
if ($qtBin) { $env:PATH = "$qtBin;$env:PATH" }

Push-Location $BuildDir
try {
    & ctest --output-on-failure -C $Config --timeout 300
    $code = $LASTEXITCODE
} finally {
    Pop-Location
}
if ($code -ne 0) { throw "测试失败（ctest exit $code）" }
Write-Host "全部测试通过。" -ForegroundColor Green
