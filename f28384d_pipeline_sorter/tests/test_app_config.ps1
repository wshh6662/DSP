$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not (Test-Path (Join-Path $root 'app_config.h'))) { throw 'Missing central app_config.h' }
$main = Get-Content (Join-Path $root 'empty_driverlib_main.c') -Raw
if ($main -match 'k3_cycle_test|K3_TEST_PHASE_TICKS') { throw 'K3 automatic cycle test is still present' }
foreach ($name in @('camera_trigger.h','turntable_speed.h','turntable_angle.h','photoelectric_sensor.h','photoelectric_tcp_server.h','rs485_modbus_port.h')) {
    $source = Get-Content (Join-Path $root $name) -Raw
    if ($source -notmatch '#include "app_config.h"') { throw "$name does not use central configuration" }
}
Write-Host 'PASS: central configuration and no automatic K3 cycle'
