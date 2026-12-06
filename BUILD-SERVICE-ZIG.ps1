[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$out = Join-Path $root 'build-zig-service'
$zig = 'E:\#CODEX\A2DP-Research\TASK-011-BUILD\deps\zig-0.15.2-portable\zig.exe'
$sbcInclude = 'E:\#CODEX\A2DP-Research\TASK-011-BUILD\deps\BC1-SBC21-user-mode-fallback\third_party\sbc'
$sbcLink = 'C:\A2DP-Research\_bt-oneshot-bridge-20261206\build-zig-service'
foreach ($p in @($zig, (Join-Path $sbcInclude 'sbc\sbc.h'), (Join-Path $sbcLink 'libsbc.dll.a'))) {
    if (!(Test-Path -LiteralPath $p)) { throw "Required build input not found: $p" }
}
New-Item -ItemType Directory -Force -Path $out | Out-Null
$env:ZIG_LOCAL_CACHE_DIR = Join-Path $out 'zig-cache'
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $out 'zig-global-cache'
New-Item -ItemType Directory -Force -Path $env:ZIG_LOCAL_CACHE_DIR,$env:ZIG_GLOBAL_CACHE_DIR | Out-Null
$includes = @(
    ('-I' + (Join-Path $root 'core\include')),
    ('-I' + (Join-Path $root 'codecs\include')),
    ('-I' + (Join-Path $root 'driver\common')),
    ('-I' + $sbcInclude)
)
$sources = @(
    'service/src/main.cpp','service/src/session.cpp','service/src/driver_io.cpp',
    'service/src/settings_store.cpp','service/src/log.cpp',
    'core/src/a2dp_codecs.c','core/src/avdtp.c','core/src/media.c',
    'core/src/pcm_ring.c','core/src/settings.c',
    'codecs/src/encoder.c','codecs/src/enc_sbc.c'
)
$objects = @()
foreach ($relative in $sources) {
    $source = Join-Path $root ($relative -replace '/', '\')
    $object = Join-Path $out (([IO.Path]::GetFileNameWithoutExtension($relative)) + '.o')
    $log = Join-Path $out (([IO.Path]::GetFileNameWithoutExtension($relative)) + '.compile.log')
    $languageArgs = if ([IO.Path]::GetExtension($relative) -eq '.cpp') { @('-std=c++17') } else { @() }
    $args = @('c++','-target','x86_64-windows-gnu') + $languageArgs + @('-O2','-g',
        '-DUNICODE','-D_UNICODE','-DOA2DP_MVP_RATE=48000','-DOA2DP_WITH_LIBSBC') + $includes +
        @('-c',$source,'-o',$object)
    & $zig @args *> $log
    if ($LASTEXITCODE -ne 0) { Get-Content -LiteralPath $log -Tail 60; throw "Compile failed: $relative ($LASTEXITCODE)" }
    $objects += $object
    Write-Output "OK $relative"
}
$exe = Join-Path $out 'oa2dpsvc.exe'
$linkLog = Join-Path $out 'oa2dpsvc.link.log'
$linkArgs = @('c++','-target','x86_64-windows-gnu','-O2','-g','-municode',
    '-o',$exe) + $objects + @((Join-Path $sbcLink 'libsbc.dll.a'),'-lcfgmgr32','-lbthprops',
    '-lshell32','-ladvapi32','-lole32')
& $zig @linkArgs *> $linkLog
if ($LASTEXITCODE -ne 0) { Get-Content -LiteralPath $linkLog -Tail 80; throw "Service link failed ($LASTEXITCODE)" }
Copy-Item -LiteralPath (Join-Path $sbcLink 'sbc.dll') -Destination (Join-Path $out 'sbc.dll') -Force
Get-FileHash $exe,(Join-Path $out 'sbc.dll') -Algorithm SHA256 | Format-Table -AutoSize

