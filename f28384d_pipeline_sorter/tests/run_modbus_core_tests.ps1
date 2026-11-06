$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$dir = Join-Path $env:TEMP 'f28384d_pipeline_sorter_tests'
New-Item -ItemType Directory -Force $dir | Out-Null
$exe = Join-Path $dir 'test_modbus_core.exe'
& gcc -std=c99 -Wall -Wextra -Werror -I $project (Join-Path $PSScriptRoot 'test_modbus_core.c') (Join-Path $project 'modbus_core.c') (Join-Path $project 'modbus_rtu_server.c') -o $exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $exe
exit $LASTEXITCODE
