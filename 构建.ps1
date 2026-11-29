<#
.SYNOPSIS
  构建 LedgerDesk 2.0（主程序 + 单元测试），并把产物放进 dist\。

.DESCRIPTION
  Qt 6.9 的 moc.exe 写不了含中文的绝对路径（"moc: Cannot create D:/文件/... Error:
  No such file or directory"），所以这里在 D:\ 下建两个纯 ASCII 的 junction 来绕开：
  D:\ld2src 指向源码目录，D:\ld2build 是真正的构建目录。构建完成后 junction 会删掉。

  构建目录本身必须是真 ASCII 路径，不能是 junction —— 否则 cmake 会拒绝
  （"preset parameter 'binaryDir' expands to a writable directory"）。

.PARAMETER Keep
  保留 D:\ld2src 与 D:\ld2build，方便排查或反复构建。

.PARAMETER NoDeploy
  只构建，不往 dist\ 里拷贝。

.PARAMETER Clean
  构建前删掉 D:\ld2build，从零开始。

.PARAMETER NoTests
  跳过单元测试（默认构建后自动跑一遍）。
#>
[CmdletBinding()]
param(
  [switch]$Keep,
  [switch]$NoDeploy,
  [switch]$Clean,
  [switch]$NoTests
)

$ErrorActionPreference = 'Stop'

$QtRoot   = 'D:\C++\QT\6.9.3\mingw_64'
$MingwBin = 'D:\C++\QT\Tools\mingw1310_64\bin'
$NinjaBin = 'D:\C++\QT\Tools\Ninja'
$CMakeBin = 'D:\C++\QT\Tools\CMake_64\bin'
$Gxx      = 'D:/C++/QT/Tools/mingw1310_64/bin/g++.exe'

$Source = $PSScriptRoot
$Dist   = Join-Path $Source 'dist'
$LinkSrc = 'D:\ld2src'
$BuildDir = 'D:\ld2build'

function Write-Step([string]$Message) {
  Write-Host ''
  Write-Host "=== $Message ===" -ForegroundColor Cyan
}

function Remove-Junction([string]$Path) {
  if (-not (Test-Path -LiteralPath $Path)) { return }
  $item = Get-Item -LiteralPath $Path -Force
  if ($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint) {
    # rmdir 删 junction 只删链接本身，不动目标
    cmd /c "rmdir `"$Path`"" 2>&1 | Out-Null
  } else {
    throw "$Path 不是 junction，拒绝删除以免误删真实目录。"
  }
}

# 1. 工具链 -------------------------------------------------------------------
Write-Step '准备工具链'
foreach ($p in @($QtRoot, $MingwBin, $NinjaBin, $CMakeBin)) {
  if (-not (Test-Path -LiteralPath $p)) { throw "找不到工具链目录：$p" }
}
$env:Path = "$QtRoot\bin;$MingwBin;$NinjaBin;$CMakeBin;$env:Path"
Write-Host "Qt      $QtRoot"
Write-Host "CMake   $(& cmake --version | Select-Object -First 1)"
Write-Host "Ninja   $(& ninja --version)"

# 2. ASCII junction ------------------------------------------------------------
Write-Step '建立 ASCII junction'
Remove-Junction $LinkSrc
& cmd /c "mklink /J `"$LinkSrc`" `"$Source`"" | Out-Null
if (-not (Test-Path -LiteralPath $LinkSrc)) { throw "junction 建立失败：$LinkSrc" }
Write-Host "$LinkSrc -> $Source"

if ($Clean -and (Test-Path -LiteralPath $BuildDir)) {
  $item = Get-Item -LiteralPath $BuildDir -Force
  if ($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint) {
    Remove-Junction $BuildDir
  } else {
    # 真目录：cmake 不接受 junction 作构建目录，所以 D:\ld2build 必须是真目录
    cmd /c "rmdir /s /q `"$BuildDir`"" 2>&1 | Out-Null
  }
  if (Test-Path -LiteralPath $BuildDir) { throw "清空构建目录失败：$BuildDir" }
  Write-Host '已清空构建目录'
}

# 3. 配置与构建 ----------------------------------------------------------------
Write-Step 'CMake 配置'
& cmake -S $LinkSrc -B $BuildDir -G Ninja `
    '-DCMAKE_BUILD_TYPE=Release' `
    "-DCMAKE_PREFIX_PATH=$QtRoot" `
    "-DCMAKE_CXX_COMPILER=$Gxx"
if ($LASTEXITCODE -ne 0) { throw "cmake 配置失败（exit $LASTEXITCODE）" }

Write-Step '编译'
& cmake --build $BuildDir
if ($LASTEXITCODE -ne 0) { throw "编译失败（exit $LASTEXITCODE）" }

$exe = Join-Path $BuildDir 'LedgerDesk.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "没找到构建产物：$exe" }
Write-Host ''
Write-Host "构建成功：$exe（$((Get-Item $exe).Length) 字节）"

# 4. 单元测试 ------------------------------------------------------------------
if (-not $NoTests) {
  Write-Step '单元测试'
  $testExe = Join-Path $BuildDir 'ledger_tests.exe'
  if (Test-Path -LiteralPath $testExe) {
    & $testExe
    if ($LASTEXITCODE -ne 0) { throw "单元测试失败（exit $LASTEXITCODE）" }
  } else {
    Write-Host '未找到 ledger_tests.exe，跳过'
  }
}

# 5. 放进 dist ----------------------------------------------------------------
if (-not $NoDeploy) {
  Write-Step '更新 dist'
  if (-not (Test-Path -LiteralPath $Dist)) { New-Item -ItemType Directory -Force -Path $Dist | Out-Null }
  Copy-Item -LiteralPath $exe -Destination (Join-Path $Dist 'LedgerDesk.exe') -Force
  Write-Host "已复制到 $Dist\LedgerDesk.exe"
  Write-Host 'Qt 依赖（dll / platforms / styles / tls / translations）若缺失，跑：'
  Write-Host "  windeployqt --release --no-compiler-runtime --no-opengl-sw --no-system-d3d-compiler --dir `"$Dist`" `"$Dist\LedgerDesk.exe`""
}

# 6. 收尾 ---------------------------------------------------------------------
if (-not $Keep) {
  Write-Step '清理 junction'
  Remove-Junction $LinkSrc
  Write-Host "已删除 $LinkSrc（构建产物留在 $BuildDir）"
  Write-Host '要重新构建直接再跑一次本脚本即可。'
}

Write-Host ''
Write-Host '完成。' -ForegroundColor Green