param(
    [ValidateSet('all', 'left', 'right')][string]$Side = 'all',
    [string]$Workspace = 'E:\CORNE ARGENTINA\zmk',
    [switch]$Clean,
    [switch]$Diagnostics
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
. (Join-Path $Workspace 'env.ps1')
& python (Join-Path $repo 'scripts/prepare_secondary_tap.py') $Workspace
if ($LASTEXITCODE -ne 0) { throw 'Secondary tap patch preparation failed' }
& (Join-Path $Workspace 'build.ps1') -Side $Side -Clean:$Clean -Diagnostics:$Diagnostics
if ($LASTEXITCODE -ne 0) { throw 'Firmware build failed' }
