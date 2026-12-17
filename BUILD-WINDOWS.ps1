# Compile and collect artifacts ONLY. Does not install, sign, modify OS or security.
[CmdletBinding()]
param([ValidateSet(44100,48000)][int]$Rate=48000,[switch]$WithService,[switch]$ClangCL)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$manifest = Get-Content -LiteralPath (Join-Path $root 'SOURCE-MANIFEST.json') -Raw | ConvertFrom-Json
$sectionTest = Join-Path $root 'tests\build-candidate\Test-TopologyEventHandlerSection.ps1'
& $sectionTest
foreach ($entry in $manifest.files) {
    $p = Join-Path $root $entry.path
    if (!(Test-Path -LiteralPath $p -PathType Leaf)) { throw "Missing source: $($entry.path)" }
    if ((Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.sha256) { throw "Source mismatch: $($entry.path)" }
}
$mode = if ($WithService) { 'full' } else { 'drivers' }
$userMode = if ($WithService) { 'ON' } else { 'OFF' }
$toolset = if ($ClangCL) { 'clangcl' } else { 'msvc' }
$build = Join-Path $root "build-bc1-$Rate-$mode-$toolset"
$out = Join-Path $build 'unsigned-artifacts'
if ($WithService -and !(Test-Path -LiteralPath (Join-Path $root 'third_party/sbc/sbc/sbc.c'))) { throw 'Use the pinned SBC 2.1 source from BUILDING.md first; driver-only build needs no SBC.' }
$cmakeArgs = @('-S',$root,'-B',$build,'-G','Visual Studio 17 2022','-A','x64','-DOA2DP_BUILD_DRIVERS=ON',"-DOA2DP_BUILD_USERMODE=$userMode",'-DOA2DP_BUILD_TESTS=ON',"-DOA2DP_MVP_RATE=$Rate")
if ($ClangCL) { $cmakeArgs += @('-T','ClangCL') }
# Keep the PE preferred image addresses in the kernel driver's address layout.
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed: $LASTEXITCODE" }
$targets = @('oa2dp','oa2dpaudio','oa2dp_tests','oa2dp_lifecycle_tests','oa2dp_reconnect_tests','oa2dp_reconnect_intent_tests','oa2dp_playback_retry_tests')
if ($WithService) { $targets += @('oa2dpsvc','test_encoders','oa2dpctl','oa2dpgui') }
& cmake --build $build --config RelWithDebInfo --target @targets
if ($LASTEXITCODE -ne 0) { throw "Compile/link failed: $LASTEXITCODE" }
& ctest --test-dir $build -C RelWithDebInfo --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "Tests failed: $LASTEXITCODE" }
New-Item -ItemType Directory -Force -Path $out | Out-Null
foreach ($name in @('oa2dp','oa2dpaudio')) {
    $dir = Join-Path $out $name
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    $bin = Join-Path $build "RelWithDebInfo/$name.sys"
    if (!(Test-Path -LiteralPath $bin -PathType Leaf)) { throw "Expected output not found: $bin" }
    Copy-Item -LiteralPath $bin -Destination $dir
    Copy-Item -LiteralPath (Join-Path $root "driver/$name/$name.inf") -Destination $dir
    $pdb = Join-Path $build "RelWithDebInfo/$name.pdb"
    if (Test-Path -LiteralPath $pdb -PathType Leaf) { Copy-Item -LiteralPath $pdb -Destination $dir }
}
if ($WithService) {
    $dir = Join-Path $out 'usermode'; New-Item -ItemType Directory -Force -Path $dir | Out-Null
    foreach ($name in @('oa2dpsvc.exe','sbc.dll','oa2dpctl.exe','oa2dpgui.exe')) {
        Copy-Item -LiteralPath (Join-Path $build "RelWithDebInfo/$name") -Destination $dir
    }
}
Get-ChildItem -LiteralPath $out -File -Recurse | Get-FileHash -Algorithm SHA256 | Format-Table -AutoSize
Write-Output "Unsigned compile artifacts: $out. NO installation or signing performed."


