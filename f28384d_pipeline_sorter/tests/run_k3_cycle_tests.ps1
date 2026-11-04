$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$source = Get-Content (Join-Path $project 'empty_driverlib_main.c') -Raw
$block = [regex]::Match($source, '(?s)#define K3_TEST_PHASE_TICKS.*?(?=#define CAMERA_BUZZER_DURATION_TICKS)').Value
if (-not $block) { throw 'Missing independent K3 cycle test.' }
if ($source -notmatch 'camera_result_output_init\(\);\s*k3_cycle_test_init\(\);' -or
    $source -notmatch 'camera_result_output_poll\(\);\s*k3_cycle_test_poll\(\);') {
    throw 'K3 test must be initialized and polled independently.'
}
$mock = @'
#include <stdint.h>
#include <assert.h>
#define GPIO_3_GPIO3 3U
#define GPIO_PIN_TYPE_OD 1U
#define GPIO_DIR_MODE_OUT 1U
static uint32_t now, pin, configured, writes;
uint32_t turntable_speed_get_tick_count(void) { return now; }
void GPIO_setPinConfig(uint32_t config) { assert(config == GPIO_3_GPIO3); configured = 1U; }
void GPIO_writePin(uint32_t p, uint32_t value) { assert(p == 3U && value <= 1U); pin = value; writes++; }
void GPIO_setPadConfig(uint32_t p, uint32_t mode) { assert(p == 3U && mode == GPIO_PIN_TYPE_OD); }
void GPIO_setDirectionMode(uint32_t p, uint32_t mode) { assert(p == 3U && mode == GPIO_DIR_MODE_OUT && pin == 1U); }
'@
$test = @'
int main(void) {
    uint32_t previous_writes;
    k3_cycle_test_init();
    assert(configured && pin == 1U && g_k3_cycle_test_enable == 1U);
    now = 5000U; k3_cycle_test_poll();
    assert(pin == 0U && g_k3_cycle_test_active == 1U);
    now = 5999U; k3_cycle_test_poll(); assert(pin == 0U);
    now = 6000U; k3_cycle_test_poll(); assert(pin == 1U);
    now = 6999U; k3_cycle_test_poll(); assert(pin == 1U);
    now = 7000U; k3_cycle_test_poll(); assert(pin == 0U);
    g_k3_cycle_test_enable = 0U; k3_cycle_test_poll();
    assert(pin == 1U && g_k3_cycle_test_active == 0U);
    now = UINT32_MAX - 100U; g_k3_cycle_test_enable = 1U; k3_cycle_test_poll();
    now = 898U; k3_cycle_test_poll(); assert(pin == 0U);
    now = 899U; k3_cycle_test_poll(); assert(pin == 1U);
    now = 1899U; k3_cycle_test_poll(); assert(pin == 0U);
    g_k3_cycle_test_enable = 2U; k3_cycle_test_poll(); assert(pin == 1U);
    g_k3_cycle_test_enable = 1U; now = 2000U; k3_cycle_test_poll(); assert(pin == 0U);
    // A blocked poll must not replay missed transitions as rapid pulses.
    now = 6500U; previous_writes = writes; k3_cycle_test_poll();
    assert(pin == 1U && writes == previous_writes + 1U);
    now = 7499U; k3_cycle_test_poll(); assert(pin == 1U);
    now = 7500U; k3_cycle_test_poll(); assert(pin == 0U);
}
'@
$dir = Join-Path $env:TEMP 'f28384d_pipeline_sorter_tests'
New-Item -ItemType Directory -Force $dir | Out-Null
$generated = Join-Path $dir 'test_k3_cycle.c'
$exe = Join-Path $dir 'test_k3_cycle.exe'
[IO.File]::WriteAllText($generated, $mock + "`n" + $block + "`n" + $test, [Text.UTF8Encoding]::new($false))
& gcc -std=c99 -Wall -Wextra -Werror $generated -o $exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host 'K3 cycle tests passed (physical output not verified).'
