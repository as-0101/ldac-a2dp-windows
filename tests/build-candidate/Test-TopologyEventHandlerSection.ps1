param([string]$SourcePath = (Join-Path $PSScriptRoot '..\..\driver\oa2dpaudio\mintopo.cpp'))
$ErrorActionPreference = 'Stop'

$section = 'default'
$eventSection = $null
foreach ($line in Get-Content -LiteralPath $SourcePath) {
    if ($line -match '^\s*#pragma\s+code_seg\("([^"]+)"\)') {
        $section = $Matches[1]
    }
    elseif ($line -match '^\s*#pragma\s+code_seg\(\)') {
        $section = 'default'
    }

    if ($line -match '^\s*static\s+NTSTATUS\s+EventHandler_Topology\b') {
        $eventSection = $section
        break
    }
}

if ($null -eq $eventSection) { throw 'EventHandler_Topology definition was not found.' }
if ($eventSection -ne 'default') {
    throw "EventHandler_Topology is assigned to pageable section '$eventSection'; PortCls requires a nonpaged event handler."
}

Write-Output 'PASS: EventHandler_Topology is in the default nonpaged code section.'
