param(
    [string]$ZigExe = "",
    [switch]$KeepSymbols
)

$ErrorActionPreference = "Stop"
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Split-Path -Parent (Split-Path -Parent $scriptDir)

if (-not $ZigExe) {
    $found = Get-ChildItem (Join-Path $root "tools\zig") -Recurse -Filter "zig.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($found) { $ZigExe = $found.FullName }
}
if (-not $ZigExe -or -not (Test-Path $ZigExe)) {
    throw "zig.exe not found. Pass -ZigExe or extract Zig into tools\zig."
}

$minhook = Join-Path $root "third_party\minhook-master"
if (-not (Test-Path (Join-Path $minhook "include\MinHook.h"))) {
    throw "MinHook not found at $minhook"
}

$objDir = Join-Path $scriptDir "obj"
$distDir = Join-Path $root "dist"
New-Item -ItemType Directory -Force -Path $objDir, $distDir | Out-Null

$commonC = @("-target", "x86_64-windows-gnu", "-mcpu=x86_64", "-fno-strict-aliasing", "-O2")
$commonCpp = @("-target", "x86_64-windows-gnu", "-mcpu=x86_64", "-fno-strict-aliasing", "-std=c++20", "-O2", "-fno-exceptions", "-fno-rtti")

$cSources = @(
    (Join-Path $minhook "src\buffer.c"),
    (Join-Path $minhook "src\hook.c"),
    (Join-Path $minhook "src\trampoline.c"),
    (Join-Path $minhook "src\hde\hde64.c")
)
$objs = @()
foreach ($src in $cSources) {
    $obj = Join-Path $objDir (([IO.Path]::GetFileNameWithoutExtension($src)) + ".o")
    & $ZigExe cc @commonC -c $src "-I$(Join-Path $minhook 'include')" -o $obj
    if ($LASTEXITCODE -ne 0) { throw "Compile failed: $src" }
    $objs += $obj
}

$cppSources = @(
    (Join-Path $scriptDir "finley_mod.cpp"),
    (Join-Path $scriptDir "winhttp_proxy.cpp")
)
foreach ($src in $cppSources) {
    $obj = Join-Path $objDir (([IO.Path]::GetFileNameWithoutExtension($src)) + ".o")
    & $ZigExe c++ @commonCpp -c $src "-I$(Join-Path $minhook 'include')" "-I$scriptDir" -o $obj
    if ($LASTEXITCODE -ne 0) { throw "Compile failed: $src" }
    $objs += $obj
}

$outDll = Join-Path $distDir "winhttp.dll"
$implib = Join-Path $objDir "winhttp.lib"
$linkArgs = @("-target", "x86_64-windows-gnu", "-mcpu=x86_64", "-shared", "-O2", "-fno-exceptions", "-fno-rtti")
if (-not $KeepSymbols) { $linkArgs += "-s" }
$linkArgs += (Join-Path $scriptDir "winhttp.def")
$linkArgs += $objs
$linkArgs += @("-lkernel32", "-Wl,--out-implib,$implib", "-o", $outDll)
& $ZigExe c++ @linkArgs
if ($LASTEXITCODE -ne 0) { throw "Link failed" }

$info = Get-Item $outDll
Write-Output ("Built {0} ({1} bytes)" -f $info.FullName, $info.Length)
