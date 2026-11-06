$ErrorActionPreference = 'Stop'

$project_root = Split-Path -Parent $PSScriptRoot
$output_directory = Join-Path $env:TEMP 'f28384d_pipeline_sorter_tests'
$test_program = Join-Path $output_directory 'test_photoelectric_tcp_server.exe'

New-Item -ItemType Directory -Force $output_directory | Out-Null

& gcc -std=c99 -Wall -Wextra -Werror -DPHOTOELECTRIC_HOST_TEST `
    -I (Join-Path $PSScriptRoot 'stubs') `
    -I $project_root `
    (Join-Path $PSScriptRoot 'test_photoelectric_tcp_server.c') `
    (Join-Path $project_root 'camera_result.c') `
    (Join-Path $project_root 'photoelectric_tcp_server.c') `
    (Join-Path $project_root 'w5500_port.c') `
    (Join-Path $project_root 'photoelectric_tcp_payload.c') `
    -o $test_program

if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

& $test_program
exit $LASTEXITCODE
