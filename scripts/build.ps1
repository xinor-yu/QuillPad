#requires -Version 7.0
<#
.SYNOPSIS
  探测 VS 2022 / CMake / Ninja / Qt 5.15.2 并构建 QuillPad。
.PARAMETER Config
  Debug 或 Release（默认 Release）。
.PARAMETER Target
  可选：只构建某个目标（如 QuillPad、tst_roundtrip）。
.PARAMETER Clean
  删除构建目录后重新配置。
.PARAMETER QtDir
  显式指定 Qt msvc2019_64 目录。
.PARAMETER BuildDir
  构建目录（默认 <repo>/build）。
.PARAMETER Generator
  VS2022（默认，稳定）或 Ninja（需 CMake/Ninja 环境自检通过）。
#>
param(
    [ValidateSet("Debug", "Release", "RelWithDebInfo")]
    [string]$Config = "Release",
    [string]$Target = "",
    [switch]$Clean,
    [string]$QtDir = "",
    [string]$BuildDir = "",
    [ValidateSet("Ninja", "VS2022")]
    [string]$Generator = "VS2022"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $BuildDir) { $BuildDir = Join-Path $root "build" }

function Find-QtDir {
    param([string]$Explicit)
    if ($Explicit) {
        if (-not (Test-Path (Join-Path $Explicit "lib\cmake\Qt5\Qt5Config.cmake"))) {
            throw "指定的 QtDir 不是有效的 Qt 5.15 开发目录：$Explicit"
        }
        return (Resolve-Path $Explicit).Path
    }
    if ($env:QUILLPAD_QT_DIR -and (Test-Path (Join-Path $env:QUILLPAD_QT_DIR "lib\cmake\Qt5\Qt5Config.cmake"))) {
        return (Resolve-Path $env:QUILLPAD_QT_DIR).Path
    }
    $candidates = @(
        "E:\A_MyTasks\手写输入法\_deps\Qt\5.15.2\msvc2019_64",
        "C:\Qt\5.15.2\msvc2019_64",
        "C:\Qt\5.15.2\msvc2019",
        "D:\Qt\5.15.2\msvc2019_64",
        "E:\Qt\5.15.2\msvc2019_64"
    )
    foreach ($c in $candidates) {
        if (Test-Path (Join-Path $c "lib\cmake\Qt5\Qt5Config.cmake")) { return (Resolve-Path $c).Path }
    }
    $found = Get-ChildItem -Path "C:\Qt", "D:\Qt", "E:\Qt" -Filter "qmake.exe" -Recurse -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match '5\.15\.\d+[\\/]msvc2019(_64)?[\\/]bin[\\/]qmake\.exe$' } |
        Select-Object -First 1
    if ($found) {
        return (Resolve-Path (Join-Path $found.DirectoryName "..")).Path
    }
    throw "未找到 Qt 5.15 msvc2019_64。请用 -QtDir 或环境变量 QUILLPAD_QT_DIR 指定。"
}

function Import-VcVars {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { throw "未找到 vswhere.exe，无法定位 Visual Studio。" }
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vsPath) { throw "未找到带 C++ 工具集的 Visual Studio 2022。" }
    $vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
    if (-not (Test-Path $vcvars)) { throw "未找到 vcvars64.bat：$vcvars" }

    $lines = cmd /c "`"$vcvars`" >nul 2>&1 && set"
    foreach ($line in $lines) {
        $idx = $line.IndexOf('=')
        if ($idx -gt 0) {
            $name = $line.Substring(0, $idx)
            $value = $line.Substring($idx + 1)
            # PATH 必须原样导入（含分号）
            Set-Item -Path "env:$name" -Value $value
        }
    }
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw "vcvars64 导入后仍找不到 cl.exe。" }
    Write-Host "MSVC: $((Get-Command cl.exe).Source)" -ForegroundColor DarkGray
}

function Find-Ninja {
    $cmd = Get-Command ninja.exe -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $candidates = @(
        "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe",
        "C:\Program Files\Microsoft Visual Studio\2022\Professional\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe",
        "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe",
        "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
    )
    foreach ($c in $candidates) { if (Test-Path $c) { return $c } }
    throw "未找到 ninja.exe。可改用 -Generator VS2022。"
}

Write-Host "== QuillPad 构建 ==" -ForegroundColor Cyan
Import-VcVars
$QtDir = Find-QtDir -Explicit $QtDir
Write-Host "Qt   : $QtDir" -ForegroundColor DarkGray

if ($Clean -and (Test-Path $BuildDir)) {
    Write-Host "清理构建目录 $BuildDir" -ForegroundColor Yellow
    Remove-Item -Recurse -Force $BuildDir
}

$cmakeArgs = @(
    "-S", $root,
    "-B", $BuildDir,
    "-DCMAKE_PREFIX_PATH=$QtDir",
    "-DQt5_DIR=$QtDir\lib\cmake\Qt5",
    "-DQUILLPAD_QT_BIN_DIR=$QtDir\bin"
)

if ($Generator -eq "Ninja") {
    $ninja = Find-Ninja
    $env:PATH = "$(Split-Path $ninja -Parent);$env:PATH"
    $cmakeArgs += @("-G", "Ninja", "-DCMAKE_BUILD_TYPE=$Config",
                    "-DCMAKE_MAKE_PROGRAM=$ninja")
} else {
    # 本机实测：MSVC + Ninja 组合下 CMake 3.28/3.31 配置阶段会崩溃（0xC0000409），
    # 与源码路径无关；VS 2022 生成器稳定。因此默认使用 VS 生成器。
    $cmakeArgs += @("-G", "Visual Studio 17 2022", "-A", "x64")
}

& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw "CMake 配置失败（exit $LASTEXITCODE）" }

$buildArgs = @("--build", $BuildDir, "--config", $Config, "--parallel")
if ($Target) { $buildArgs += @("--target", $Target) }
& cmake @buildArgs
if ($LASTEXITCODE -ne 0) { throw "构建失败（exit $LASTEXITCODE）" }

Write-Host "构建完成：$BuildDir ($Config, $Generator)" -ForegroundColor Green
