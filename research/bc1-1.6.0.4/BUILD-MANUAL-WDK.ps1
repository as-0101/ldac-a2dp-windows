[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$out = Join-Path $root 'build-manual-wdk'
$cc = 'C:\Program Files\LLVM\bin\clang-cl.exe'
$k = 'C:\Program Files (x86)\Windows Kits\10\Include\10.0.28000.0'
$s = 'C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0'
$w = 'C:\Program Files (x86)\Windows Kits\10\Include\wdf\kmdf\1.15'
foreach ($p in @($cc, (Join-Path $k 'km\portcls.h'), (Join-Path $w 'wdf.h'))) {
    if (!(Test-Path -LiteralPath $p)) { throw "Required build input not found: $p" }
}
New-Item -ItemType Directory -Force -Path $out | Out-Null
$common = @('/nologo','/c','/kernel','/Zp8','/GR-','/Gz','/Oi','/Zi','/W0','/guard:cf',
    '/clang:-Wno-c++11-narrowing','/D_AMD64_=1','/DAMD64=1','/D_WIN64=1','/DWINNT=1',
    '/DNTDDI_VERSION=0x0A000008','/DWINVER=0x0A00','/D_WIN32_WINNT=0x0A00',
    ('/I' + (Join-Path $k 'km')),('/I' + (Join-Path $k 'shared')),
    ('/I' + (Join-Path $k 'km\crt')),('/I' + (Join-Path $s 'shared')),('/I' + $w))
$audio = @('/DPC_IMPLEMENTATION=1','/DUNICODE=1','/D_UNICODE=1','/D_NEW_DELETE_OPERATORS_=1',
    ('/I' + (Join-Path $root 'core\include')),('/I' + (Join-Path $root 'driver\common')))
$sources = @('driver/oa2dp/driver.c','driver/oa2dp/l2cap.c','driver/oa2dpaudio/adapter.cpp',
    'driver/oa2dpaudio/control.cpp','driver/oa2dpaudio/minwavert.cpp',
    'driver/oa2dpaudio/minwavertstream.cpp','driver/oa2dpaudio/mintopo.cpp',
    'driver/oa2dpaudio/newdelete.cpp','driver/oa2dpaudio/ring.c','core/src/pcm_ring.c')
$failed = @()
foreach ($relative in $sources) {
    $driver = if ($relative -like 'driver/oa2dp/*') { 'oa2dp' } else { 'oa2dpaudio' }
    $source = Join-Path $root ($relative -replace '/', '\')
    $object = Join-Path $out ($driver + '-' + [IO.Path]::GetFileNameWithoutExtension($relative) + '.obj')
    $arguments = @($common)
    if ($driver -eq 'oa2dpaudio') { $arguments += $audio }
    $arguments += @(('/Fo' + $object),$source)
    $log = Join-Path $out ($driver + '-' + [IO.Path]::GetFileNameWithoutExtension($relative) + '.log')
    & $cc @arguments *> $log
    if ($LASTEXITCODE -ne 0) {
        $failed += ($relative + ': ' + $LASTEXITCODE)
        Write-Output ('FAIL ' + $relative + ' exit=' + $LASTEXITCODE)
    } else { Write-Output ('OK ' + $relative) }
}
if ($failed.Count) { Write-Output ('FAILED=' + ($failed -join '; ')); exit 1 }
Write-Output 'ALL DRIVER SOURCES COMPILED'
