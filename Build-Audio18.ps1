$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
# Build only the audio filter using the guest WDK and existing x64 libraries.
# Keep the service and transport binaries unchanged for this experiment.
$vc='C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207'
$bin="$vc\bin\Hostx64\x64"
$inc='C:\A2DP-Research\wdk-nuget-10.0.26100.6584\c\Include\10.0.26100.0'
$sdk='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0'
$lib='C:\A2DP-Test\BC1-1.6.0.3-msvc-build\lib'
New-Item -ItemType Directory pkg -Force | Out-Null
Get-Content driver\oa2dpaudio\oa2dpaudio.inf | Set-Content pkg\oa2dpaudio.inf -Encoding ASCII
$src=(Get-ChildItem driver\oa2dpaudio\*.cpp,driver\oa2dpaudio\ring.c,core\src\pcm_ring.c).FullName
& "$bin\cl.exe" /nologo /c /kernel /Zp8 /GR- /Gz /Oi /O2 /W3 /guard:cf /D_AMD64_=1 /DAMD64=1 /D_WIN64=1 /DWINNT=1 /DNTDDI_VERSION=0x0A000008 /DWINVER=0x0A00 /D_WIN32_WINNT=0x0A00 /DPC_IMPLEMENTATION=1 /DUNICODE=1 /D_UNICODE=1 /D_NEW_DELETE_OPERATORS_=1 /Icore\include /Idriver\common "/I$inc\km" "/I$inc\shared" "/I$inc\km\crt" "/I$sdk\shared" "/I$sdk\ucrt" "/I$vc\include" $src
if($LASTEXITCODE){throw 'compile'}
# Link only this build's object files. Fail before signing if a source
# did not compile or the WDK libraries cannot resolve the kernel imports.
$obj=$src | ForEach-Object {[IO.Path]::GetFileNameWithoutExtension($_)+'.obj'}
& "$bin\link.exe" /nologo /machine:x64 /driver /entry:GsDriverEntry /subsystem:native /nodefaultlib /opt:ref /incremental:no /version:10.0 /dynamicbase /fixed:no /guard:cf "/libpath:$lib" /out:pkg\oa2dpaudio.sys $obj ntoskrnl.lib hal.lib wmilib.lib bufferoverflowfastfailk.lib portcls.lib stdunk.lib libcntpr.lib
if($LASTEXITCODE){throw 'link'}
(Get-FileHash pkg\oa2dpaudio.sys).Hash
