$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
# Use the existing x64 compiler and SDK in WIN2022-CODEX.
# Link against the same SBC DLL import library as the BC1 guest build.
$vc='C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207'
$kit='C:\Program Files (x86)\Windows Kits\10'
$base='C:\A2DP-Research\BC1-source'
$env:INCLUDE="$vc\include;$kit\Include\10.0.26100.0\ucrt;$kit\Include\10.0.26100.0\shared;$kit\Include\10.0.26100.0\um"
$env:LIB="$vc\lib\x64;$kit\Lib\10.0.26100.0\ucrt\x64;$kit\Lib\10.0.26100.0\um\x64;$base\build-bc1-48000-full-msvc\RelWithDebInfo"
# Build the service from clean object inputs with the established 48 kHz configuration.
# Exclude optional codecs and other tools from this SBC diagnostic build.
$src=(Get-ChildItem service\src\*.cpp,core\src\*.c,codecs\src\encoder.c,codecs\src\enc_sbc.c).FullName
& "$vc\bin\Hostx64\x64\cl.exe" /nologo /utf-8 /MT /O2 /EHsc /std:c++17 /DUNICODE /D_UNICODE /DOA2DP_MVP_RATE=48000 /DOA2DP_WITH_LIBSBC /Dssize_t=intptr_t /Icore\include /Icodecs\include /Idriver\common "/I$base\third_party\sbc" $src /Fe:oa2dpsvc.exe /link sbc.lib cfgmgr32.lib bthprops.lib shell32.lib advapi32.lib ole32.lib user32.lib uuid.lib
if($LASTEXITCODE){throw 'MSVC failed'}
(Get-FileHash .\oa2dpsvc.exe).Hash
