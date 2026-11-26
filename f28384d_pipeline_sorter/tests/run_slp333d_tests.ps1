$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $env:TEMP 'f28384d_pipeline_sorter_tests'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$exe = Join-Path $out 'test_slp333d.exe'
& gcc -std=c99 -Wall -Wextra -Werror -I (Join-Path $PSScriptRoot 'stubs') -I $root `
    (Join-Path $PSScriptRoot 'test_slp333d.c') (Join-Path $root 'weighing/slp333d.c') -o $exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $exe
exit $LASTEXITCODE
