$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$source = Get-Content (Join-Path $project 'empty_driverlib_main.c') -Raw
if ($source -match 'k3_cycle_test|K3_TEST_PHASE') { throw 'Automatic K3 cycle must be removed' }
if ($source -notmatch 'GPIO_writePin\(APP_UNUSED_K3_GPIO, APP_OUTPUT_OFF_LEVEL\)' -or $source -notmatch 'unused_output_init\(\);') { throw 'K3 must initialize to off' }
Write-Host 'PASS: K3 initializes off with no automatic cycle'
