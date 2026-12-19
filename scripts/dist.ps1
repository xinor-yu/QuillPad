#requires -Version 7.0
<#
.SYNOPSIS
  构建并生成 dist/ 发布包（手写打包：exe + Qt DLL + platforms + styles + 插件 + MSVC 运行库），
  然后做一次启动冒烟验证。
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
if ($qtCandidates.Count -eq 0) { throw "未找到 Qt 安装目录，无法打包。" }
$qt = (Resolve-Path $qtCandidates[0]).Path

$bin = Join-Path $BuildDir "bin"
$dist = Join-Path $root "dist"
if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
New-Item -ItemType Directory -Force $dist | Out-Null
foreach ($sub in @("platforms", "styles", "imageformats", "plugins")) {
    New-Item -ItemType Directory -Force (Join-Path $dist $sub) | Out-Null
}

# 1) 主程序 + 插件
Copy-Item (Join-Path $bin "QuillPad.exe") $dist
Copy-Item (Join-Path $bin "plugins\*.dll") (Join-Path $dist "plugins") -ErrorAction SilentlyContinue

# 2) Qt 运行库（无 windeployqt，按模块手写清单）
$qtDlls = @("Qt5Core.dll", "Qt5Gui.dll", "Qt5Widgets.dll", "Qt5Concurrent.dll")
foreach ($dll in $qtDlls) {
    $src = Join-Path $qt "bin\$dll"
    if (-not (Test-Path $src)) { throw "缺少 Qt DLL：$src" }
    Copy-Item $src $dist
}

# 3) Qt 插件：平台（必需）、样式（可选）、图片格式（ico/jpeg/gif）
Copy-Item (Join-Path $qt "plugins\platforms\qwindows.dll") (Join-Path $dist "platforms")
$style = Join-Path $qt "plugins\styles\qwindowsvistastyle.dll"
if (Test-Path $style) { Copy-Item $style (Join-Path $dist "styles") }
foreach ($img in @("qgif.dll", "qico.dll", "qjpeg.dll")) {
    $src = Join-Path $qt "plugins\imageformats\$img"
    if (Test-Path $src) { Copy-Item $src (Join-Path $dist "imageformats") }
}

# 4) MSVC 运行库（/MD 运行时）
$system32 = "$env:SystemRoot\System32"
foreach ($dll in @("vcruntime140.dll", "vcruntime140_1.dll", "msvcp140.dll")) {
    $src = Join-Path $system32 $dll
    if (Test-Path $src) {
        Copy-Item $src $dist
    } else {
        Write-Warning "未找到 $dll，目标机需要安装 VC++ 2015-2022 运行库。"
    }
}

# 5) 说明与文档
$readme = @"
QuillPad 1.0（离线版）

运行：双击 QuillPad.exe
注意：本项目不含任何 AI 功能，也不联网；项目名为沿用的产品名。

插件：plugins/ 目录下的 DLL 会自动加载。
配置：写入 %LOCALAPPDATA%\QuillPad\QuillPad\logs\ 与注册表 HKCU\Software\QuillPad。
"@
Set-Content -Path (Join-Path $dist "README.txt") -Value $readme -Encoding utf8
Copy-Item (Join-Path $root "docs") $dist -Recurse

$total = (Get-ChildItem $dist -Recurse -File | Measure-Object -Property Length -Sum).Sum
Write-Host ("dist 大小：{0:N1} MB" -f ($total / 1MB))

# 6) 冒烟验证：从 dist 启动并等待就绪标记
$readyFile = Join-Path $env:TEMP "quillpad-dist-ready.txt"
Remove-Item $readyFile -ErrorAction SilentlyContinue
$proc = Start-Process -FilePath (Join-Path $dist "QuillPad.exe") `
    -ArgumentList @("--startup-probe", $readyFile, "--no-session", "--no-plugins") -PassThru
$deadline = (Get-Date).AddSeconds(20)
while ((Get-Date) -lt $deadline -and -not (Test-Path $readyFile)) {
    Start-Sleep -Milliseconds 100
    $proc.Refresh()
    if ($proc.HasExited) { break }
}
$ok = Test-Path $readyFile
if (-not $proc.HasExited) {
    $proc.Kill()
    if (-not $proc.WaitForExit(3000)) {
        & taskkill /PID $proc.Id /T /F 2>$null | Out-Null
    }
}
if (-not $ok) { throw "dist 启动冒烟验证失败：未生成就绪文件。" }

Write-Host "dist 冒烟验证通过：$dist" -ForegroundColor Green
