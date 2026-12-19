#requires -Version 7.0
<#
.SYNOPSIS
  对真实可执行文件做 GUI 冒烟验收：启动 → 按键驱动 → 截图存证 → 正常退出。
.DESCRIPTION
  通过 Win32 PrintWindow 抓取主窗口位图，用 WScript.Shell SendKeys 驱动快捷键。
  每个场景独立进程，结束后校验退出码与日志中是否出现 ERROR/FATAL。
  产物写入 -OutDir（默认 build\gui-check），不修改项目文件。
.PARAMETER Exe
  QuillPad.exe 路径（默认 build\bin\QuillPad.exe）。
.PARAMETER OutDir
  截图输出目录。
.PARAMETER Scenario
  要跑的场景：all / basic / preview / dark / find / json / large / gb18030 / binary。
.PARAMETER KeepOpen
  受控调试用：不自动关闭窗口。
#>
param(
    [string]$Exe = "",
    [string]$OutDir = "",
    [ValidateSet("all", "basic", "preview", "dark", "find", "json", "large", "gb18030", "binary")]
    [string]$Scenario = "all",
    [switch]$KeepOpen
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $Exe) { $Exe = Join-Path $root "build\bin\QuillPad.exe" }
if (-not $OutDir) { $OutDir = Join-Path $root "build\gui-check" }
$Exe = (Resolve-Path $Exe).Path
New-Item -ItemType Directory -Force $OutDir | Out-Null

# build\bin 下没有 Qt DLL：若 exe 同级缺少 Qt5Core.dll，把探测到的 Qt bin 注入 PATH。
if (-not (Test-Path (Join-Path (Split-Path $Exe -Parent) "Qt5Core.dll"))) {
    $qtCandidates = @(@(
        $env:QUILLPAD_QT_DIR,
        "E:\A_MyTasks\手写输入法\_deps\Qt\5.15.2\msvc2019_64",
        "C:\Qt\5.15.2\msvc2019_64"
    ) | Where-Object { $_ -and (Test-Path (Join-Path $_ "bin\Qt5Core.dll")) })
    if ($qtCandidates.Count -eq 0) { throw "未找到 Qt：build\bin 需要 Qt DLL，请设置 QUILLPAD_QT_DIR 或改用 dist\QuillPad.exe。" }
    $env:PATH = "$((Resolve-Path (Join-Path $qtCandidates[0] "bin")).Path);$env:PATH"
    Write-Host "Qt bin -> PATH: $($qtCandidates[0])\bin" -ForegroundColor DarkGray
}

if (-not ("QuillPadGui" -as [type])) {
    # pwsh 7（.NET Core）把 System.Drawing 拆成多个程序集，需显式引用整组。
    Add-Type -AssemblyName System.Drawing.Common
    $drawingDir = Split-Path ([System.Drawing.Bitmap].Assembly.Location)
    $drawingRefs = @()
    foreach ($asm in @("System.Drawing.Common.dll", "System.Private.Windows.GdiPlus.dll",
                       "System.Private.Windows.Core.dll", "System.Drawing.Primitives.dll")) {
        $candidate = Join-Path $drawingDir $asm
        if (Test-Path $candidate) {
            $drawingRefs += $candidate
        } else {
            $drawingRefs += ([System.Reflection.Assembly]::Load([IO.Path]::GetFileNameWithoutExtension($asm))).Location
        }
    }
    Add-Type -ReferencedAssemblies $drawingRefs -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public static class QuillPadGui
{
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left, Top, Right, Bottom; }

    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdcBlt, uint nFlags);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();

    public const uint PW_RENDERFULLCONTENT = 2;

    public static Bitmap Capture(IntPtr hwnd, out bool usedPrintWindow)
    {
        RECT r;
        GetWindowRect(hwnd, out r);
        int w = Math.Max(1, r.Right - r.Left);
        int h = Math.Max(1, r.Bottom - r.Top);
        var bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        usedPrintWindow = false;
        using (var g = Graphics.FromImage(bmp))
        {
            IntPtr hdc = g.GetHdc();
            try { usedPrintWindow = PrintWindow(hwnd, hdc, PW_RENDERFULLCONTENT); }
            finally { g.ReleaseHdc(hdc); }
        }
        if (!usedPrintWindow)
        {
            using (var g = Graphics.FromImage(bmp))
            {
                g.CopyFromScreen(r.Left, r.Top, 0, 0, new Size(w, h), CopyPixelOperation.SourceCopy);
            }
        }
        return bmp;
    }
}
'@
}
[void][QuillPadGui]::SetProcessDPIAware()

$wsh = New-Object -ComObject WScript.Shell
$logPath = Join-Path $env:LOCALAPPDATA "QuillPad\QuillPad\logs\app.log"

function Get-PersistedTheme {
    try {
        $key = "HKCU:\Software\QuillPad\QuillPad\ui"
        if (Test-Path $key) {
            $value = (Get-ItemProperty -Path $key -Name "theme" -ErrorAction Stop).theme
            if ($value -eq "dark") { return "dark" }
        }
    } catch { }
    return "light"
}

# 关闭残留的模态框（如 JSON 校验结果 / 另存为确认）。前台不是主窗口时按 Esc。
function Dismiss-ModalDialogs {
    param([System.Diagnostics.Process]$Proc)
    for ($i = 0; $i -lt 3; $i++) {
        $fg = [QuillPadGui]::GetForegroundWindow()
        if ($fg -eq [IntPtr]::Zero -or $fg -eq $Proc.MainWindowHandle) { return }
        $wsh.SendKeys("{ESC}")
        Start-Sleep -Milliseconds 350
    }
}

function Wait-MainWindow {
    param([System.Diagnostics.Process]$Proc, [int]$TimeoutMs = 15000)
    $deadline = (Get-Date).AddMilliseconds($TimeoutMs)
    while ((Get-Date) -lt $deadline) {
        $Proc.Refresh()
        if ($Proc.HasExited) { return $false }
        if ($Proc.MainWindowHandle -ne [IntPtr]::Zero) {
            Start-Sleep -Milliseconds 400
            $Proc.Refresh()
            if ($Proc.MainWindowHandle -ne [IntPtr]::Zero) { return $true }
        }
        Start-Sleep -Milliseconds 120
    }
    return $false
}

function Save-Shot {
    param([System.Diagnostics.Process]$Proc, [string]$Name, [switch]$Foreground)
    $hwnd = if ($Foreground) { [QuillPadGui]::GetForegroundWindow() } else { $Proc.MainWindowHandle }
    if ($hwnd -eq [IntPtr]::Zero) { throw "窗口句柄为空，无法截图：$Name" }
    if (-not $Foreground) {
        [void][QuillPadGui]::ShowWindow($hwnd, 9)   # SW_RESTORE
        [void][QuillPadGui]::SetForegroundWindow($hwnd)
        Start-Sleep -Milliseconds 250
    }
    $usedPw = $false
    $bmp = [QuillPadGui]::Capture($hwnd, [ref]$usedPw)
    $width = $bmp.Width; $height = $bmp.Height
    $path = Join-Path $OutDir "$Name.png"
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    Write-Host ("  [shot] {0} ({1}x{2}, printWindow={3})" -f $path, $width, $height, $usedPw)
    return $path
}

function Send-Keys {
    param([System.Diagnostics.Process]$Proc, [string]$Keys, [int]$SettleMs = 900)
    $hwnd = $Proc.MainWindowHandle
    [void][QuillPadGui]::SetForegroundWindow($hwnd)
    Start-Sleep -Milliseconds 250
    $wsh.SendKeys($Keys)
    Start-Sleep -Milliseconds $SettleMs
}

$fixtures = Join-Path $root "tests\fixtures"
$results = @()

function Invoke-Scenario {
    param(
        [string]$Name,
        [string[]]$Arguments,
        [scriptblock]$Steps
    )
    Write-Host "== 场景：$Name ==" -ForegroundColor Cyan
    $logStart = if (Test-Path $logPath) { (Get-Item $logPath).Length } else { 0 }
    # Start-Process 不会为数组元素自动加引号；路径含空格时必须自己引起来，
    # 否则 "E:\path with spaces\sample.md" 会被拆成多个位置参数。
    $argLine = (@($Arguments) | ForEach-Object {
            if ($_ -match '\s') { '"' + $_ + '"' } else { $_ }
        }) -join ' '
    $proc = Start-Process -FilePath $Exe -ArgumentList $argLine -PassThru
    $row = [ordered]@{ Scenario = $Name; Started = $false; Shots = 0; ExitCode = $null; ErrorsInLog = 0; Verdict = "FAIL" }
    try {
        if (-not (Wait-MainWindow -Proc $proc)) {
            throw "15 秒内未出现主窗口"
        }
        $row.Started = $true
        if ($Steps) { $count = & $Steps $proc; $row.Shots = [int]$count }
        if ($KeepOpen) {
            $row.Verdict = "MANUAL"
            return
        }
        if (-not $proc.HasExited) {
            # 用 WM_CLOSE 走 QMainWindow::closeEvent（等价于点关闭按钮 / Alt+F4），
            # 比 SendKeys 稳定：后者依赖前台焦点，会被编辑器子控件吞掉。
            Dismiss-ModalDialogs -Proc $proc
            if (-not $proc.CloseMainWindow()) { throw "CloseMainWindow 失败（窗口可能已无响应）" }
            if (-not $proc.WaitForExit(8000)) {
                $proc.Kill()
                throw "关闭后 8 秒未退出（可能有未保存询问）"
            }
        }
        $row.ExitCode = $proc.ExitCode
        if (Test-Path $logPath) {
            $text = Get-Content $logPath -Raw -Encoding utf8
            $tail = $text.Substring([Math]::Min($logStart, $text.Length))
            $row.ErrorsInLog = ([regex]::Matches($tail, '\[(ERROR|FATAL)\]')).Count
        }
        $row.Verdict = if ($row.ExitCode -eq 0 -and $row.ErrorsInLog -eq 0) { "PASS" } else { "FAIL" }
    } catch {
        $row.Error = $_.Exception.Message
        if ($proc -and -not $proc.HasExited) { $proc.Kill() }
        Write-Host ("  [fail] {0}" -f $_.Exception.Message) -ForegroundColor Red
    } finally {
        $script:results += [pscustomobject]$row
    }
}

$scenarios = @{
    basic = @{
        Args  = @("--no-session")
        Steps = {
            param($p)
            Save-Shot $p "01-basic-empty" | Out-Null
            1
        }
    }
    preview = @{
        Args  = @("--no-session", (Join-Path $fixtures "sample.md"))
        Steps = {
            param($p)
            $n = 0
            Save-Shot $p "02a-preview-off" | Out-Null; $n++
            Send-Keys $p "{F9}"
            Save-Shot $p "02b-preview-on" | Out-Null; $n++
            $n
        }
    }
    dark = @{
        Args  = @("--no-session", (Join-Path $fixtures "sample.md"))
        Steps = {
            param($p)
            $before = Get-PersistedTheme
            if ($before -ne "dark") { Send-Keys $p "^+d" }
            Save-Shot $p "03-dark-theme" | Out-Null
            if ($before -ne "dark") { Send-Keys $p "^+d" }   # 还原，避免影响后续场景
            1
        }
    }
    find = @{
        Args  = @("--no-session", (Join-Path $fixtures "sample.md"))
        Steps = {
            param($p)
            Send-Keys $p "^f"
            Send-Keys $p "sample" 600
            Save-Shot $p "04-find-bar" | Out-Null
            1
        }
    }
    json = @{
        Args  = @("--no-session", (Join-Path $fixtures "sample.json"))
        Steps = {
            param($p)
            Save-Shot $p "05a-json" | Out-Null
            Send-Keys $p "^+j"
            # 校验结果以模态框给出；前台窗口不是主窗口时截前台，再关掉弹窗。
            if ([QuillPadGui]::GetForegroundWindow() -ne $p.MainWindowHandle) {
                Save-Shot $p "05b-json-validated" -Foreground | Out-Null
                Send-Keys $p "{ENTER}" 500
            } else {
                Save-Shot $p "05b-json-validated" | Out-Null
            }
            2
        }
    }
    gb18030 = @{
        Args  = @("--no-session", (Join-Path $fixtures "gb18030-sample.txt"))
        Steps = {
            param($p)
            Save-Shot $p "06-gb18030" | Out-Null
            1
        }
    }
    binary = @{
        Args  = @("--no-session", (Join-Path $fixtures "binary-sample.dat"))
        Steps = {
            param($p)
            Save-Shot $p "07-binary-readonly" | Out-Null
            1
        }
    }
}

$names = if ($Scenario -eq "all") { @("basic", "preview", "dark", "find", "json", "gb18030", "binary") } else { @($Scenario) }
foreach ($n in $names) {
    $s = $scenarios[$n]
    Invoke-Scenario -Name $n -Arguments $s.Args -Steps $s.Steps
}

Write-Host ""
$results | Format-Table -AutoSize | Out-String | Write-Host
$failed = @($results | Where-Object { $_.Verdict -eq "FAIL" })
if ($failed.Count -gt 0) {
    Write-Host ("GUI 冒烟：{0}/{1} 通过，{2} 失败" -f ($results.Count - $failed.Count), $results.Count, $failed.Count) -ForegroundColor Red
    exit 1
}
Write-Host ("GUI 冒烟：{0}/{0} 通过" -f $results.Count) -ForegroundColor Green
