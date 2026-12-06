[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$out = Join-Path $root 'build-manual-wdk'
$lib = 'C:\Program Files (x86)\Windows Kits\10\Lib\10.0.28000.0\km\x64'
$wdf = 'C:\Program Files (x86)\Windows Kits\10\Lib\wdf\kmdf\x64\1.15'
$link = 'C:\Program Files\LLVM\bin\lld-link.exe'
foreach ($p in @($link, (Join-Path $lib 'portcls.lib'), (Join-Path $wdf 'WdfDriverEntry.lib'))) {
    if (!(Test-Path -LiteralPath $p)) { throw "Required link input not found: $p" }
}
$base = @('/nologo','/machine:x64','/driver','/subsystem:native','/nodefaultlib','/opt:ref',
    '/incremental:no','/debug','/version:10.0','/dynamicbase','/fixed:no','/guard:cf',
    ('/libpath:' + $lib))
$transportObjects = @((Join-Path $out 'oa2dp-driver.obj'),(Join-Path $out 'oa2dp-l2cap.obj'))
$transportArgs = @($base) + @('/entry:FxDriverEntry','/base:0x1C1000000',('/libpath:' + $wdf),
    ('/out:' + (Join-Path $out 'oa2dp.sys')),('/pdb:' + (Join-Path $out 'oa2dp.pdb'))) +
    $transportObjects + @('ntoskrnl.lib','hal.lib','wmilib.lib','bufferoverflowfastfailk.lib',
    (Join-Path $wdf 'WdfDriverEntry.lib'),(Join-Path $wdf 'WdfLdr.lib'))
& $link @transportArgs *> (Join-Path $out 'oa2dp-link.log')
if ($LASTEXITCODE -ne 0) { Write-Output ('oa2dp link failed: ' + $LASTEXITCODE); Get-Content (Join-Path $out 'oa2dp-link.log') -Tail 40; exit 1 }
$audioObjects = @('adapter','control','minwavert','minwavertstream','mintopo','newdelete','ring','pcm_ring') |
    ForEach-Object { Join-Path $out ('oa2dpaudio-' + $_ + '.obj') }
$audioArgs = @($base) + @('/entry:GsDriverEntry','/base:0x1C2000000',
    ('/out:' + (Join-Path $out 'oa2dpaudio.sys')),('/pdb:' + (Join-Path $out 'oa2dpaudio.pdb'))) +
    $audioObjects + @('ntoskrnl.lib','hal.lib','wmilib.lib','bufferoverflowfastfailk.lib',
    'portcls.lib','stdunk.lib','libcntpr.lib')
& $link @audioArgs *> (Join-Path $out 'oa2dpaudio-link.log')
if ($LASTEXITCODE -ne 0) { Write-Output ('oa2dpaudio link failed: ' + $LASTEXITCODE); Get-Content (Join-Path $out 'oa2dpaudio-link.log') -Tail 40; exit 1 }
Get-FileHash (Join-Path $out 'oa2dp.sys'),(Join-Path $out 'oa2dpaudio.sys'),
    (Join-Path $out 'oa2dp.pdb'),(Join-Path $out 'oa2dpaudio.pdb') -Algorithm SHA256 | Format-Table -AutoSize
