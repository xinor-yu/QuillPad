#requires -Version 7.0
<#
.SYNOPSIS
  生成编码矩阵 / 二进制 / 混合换行样例，以及 1/10/100 MB 性能 fixture。
.PARAMETER OutDir
  输出目录（默认 tests/fixtures）。
.PARAMETER Perf
  同时生成 1/10/100 MB 性能 fixture（较慢、占空间）。
#>
param(
    [string]$OutDir = "",
    [switch]$Perf
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $OutDir) { $OutDir = Join-Path $root "tests\fixtures" }
New-Item -ItemType Directory -Force $OutDir | Out-Null

function Convert-Eol {
    param([string]$Text, [string]$Eol, [bool]$Trailing)
    $lf = $Text.Replace("`r`n", "`n").Replace("`r", "`n")
    $result = $lf.Replace("`n", $Eol)
    if ($Trailing) { $result += $Eol }
    return $result
}

function Write-Encoded {
    param([string]$Path, [string]$Text, [string]$Encoding, [string]$Eol, [bool]$Trailing)
    $content = Convert-Eol -Text $Text -Eol $Eol -Trailing $Trailing
    $preamble = [byte[]]@()
    switch ($Encoding) {
        "utf8"      { $enc = [Text.UTF8Encoding]::new($false) }
        "utf8bom"   { $enc = [Text.UTF8Encoding]::new($false); $preamble = [byte[]](0xEF, 0xBB, 0xBF) }
        "utf16le"   { $enc = [Text.UnicodeEncoding]::new($false, $false); $preamble = [byte[]](0xFF, 0xFE) }
        "utf16be"   { $enc = [Text.UnicodeEncoding]::new($true, $false); $preamble = [byte[]](0xFE, 0xFF) }
        "gb18030"   { $enc = [Text.Encoding]::GetEncoding(54936) }
        default     { throw "未知编码：$Encoding" }
    }
    $body = $enc.GetBytes($content)
    $bytes = New-Object byte[] ($preamble.Length + $body.Length)
    if ($preamble.Length -gt 0) { [Array]::Copy($preamble, 0, $bytes, 0, $preamble.Length) }
    [Array]::Copy($body, 0, $bytes, $preamble.Length, $body.Length)
    [IO.File]::WriteAllBytes($Path, $bytes)
}

$encodings = @("utf8", "utf8bom", "utf16le", "utf16be", "gb18030")
$eols = @{ "lf" = "`n"; "crlf" = "`r`n"; "cr" = "`r" }
$matrixDir = Join-Path $OutDir "encoding-matrix"
New-Item -ItemType Directory -Force $matrixDir | Out-Null

$count = 0
foreach ($enc in $encodings) {
    $text = if ($enc -eq "gb18030") { "第一行中文`nsecond line`n第三行尾" }
            else { "第一行中文`nsecond line`n第三行尾😀" }
    foreach ($eolName in $eols.Keys) {
        foreach ($trailing in @($false, $true)) {
            $suffix = if ($trailing) { "tail" } else { "notail" }
            $name = "$enc-$eolName-$suffix.txt"
            Write-Encoded -Path (Join-Path $matrixDir $name) -Text $text -Encoding $enc `
                -Eol $eols[$eolName] -Trailing $trailing
            $count++
        }
    }
}

# 二进制样例（前 8 KB 含 NUL）
$binary = [byte[]](0x4D, 0x5A, 0x90, 0x00, 0x03, 0x00, 0x00, 0x00) +
          [Text.Encoding]::ASCII.GetBytes("PADDING" * 64)
[IO.File]::WriteAllBytes((Join-Path $OutDir "binary-sample.dat"), $binary)

# 混合换行样例
[IO.File]::WriteAllText((Join-Path $OutDir "mixed-eol.txt"),
    "第一行`r`n第二行`n第三行`r第四行`r`n", [Text.UTF8Encoding]::new($false))

# GB18030 中文样例（可用「编码 → 重新解释」演示）
Write-Encoded -Path (Join-Path $OutDir "gb18030-sample.txt") -Text "中文 GB18030 样例`n第二行" `
    -Encoding "gb18030" -Eol "`r`n" -Trailing $true

Write-Host "编码矩阵：$count 个文件 -> $matrixDir"

if ($Perf) {
    $perfDir = Join-Path $OutDir "perf"
    New-Item -ItemType Directory -Force $perfDir | Out-Null
    $line = "第000001行 The quick brown fox jumps over the lazy dog 0123456789 abcdefghijklmnopqrstuvwxyz 中文混排测试`r`n"
    foreach ($mb in @(1, 10, 100)) {
        $target = $mb * 1024 * 1024
        $path = Join-Path $perfDir ("perf-{0}MB.txt" -f $mb)
        if ((Test-Path $path) -and ((Get-Item $path).Length -ge $target)) {
            Write-Host "已存在：$path"
            continue
        }
        Write-Host "生成 $mb MB fixture ..."
        $chunk = $line * 1000
        $chunkBytes = [Text.Encoding]::UTF8.GetByteCount($chunk)
        $sb = [Text.StringBuilder]::new($target + $chunk.Length)
        $written = 0
        while ($written -lt $target) {
            [void]$sb.Append($chunk)
            $written += $chunkBytes
        }
        [IO.File]::WriteAllText($path, $sb.ToString(), [Text.UTF8Encoding]::new($false))
        Write-Host "  -> $path ($((Get-Item $path).Length) bytes)"
    }
}

Write-Host "fixture 生成完成：$OutDir" -ForegroundColor Green
