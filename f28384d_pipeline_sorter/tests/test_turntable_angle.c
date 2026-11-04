#include "turntable_angle.h"

#include "driverlib.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static uint32_t stub_disable_global_count = 0U;
static uint32_t stub_enable_global_count = 0U;

bool Interrupt_disableGlobal(void)
{
    stub_disable_global_count++;
    return false;
}

bool Interrupt_enableGlobal(void)
{
    stub_enable_global_count++;
    return false;
}

int main(void)
{
    turntable_angle_init();

    assert(g_turntable_angle_accumulated_counts == 0);
    assert(turntable_angle_get_degrees_x100() == 0);

    // 2500 / 10000 圈正好是 90.00 度。
    turntable_angle_update_delta(2500);
    assert(g_turntable_angle_accumulated_counts == 2500);
    assert(turntable_angle_get_degrees_x100() == 9000);

    // 一圈最后一个计数对应 359.96 度，再前进一个计数回到 0.00 度。
    turntable_angle_update_delta(7499);
    assert(g_turntable_angle_accumulated_counts == 9999);
    assert(turntable_angle_get_degrees_x100() == 35996);
    turntable_angle_update_delta(1);
    assert(g_turntable_angle_accumulated_counts == 0);
    assert(turntable_angle_get_degrees_x100() == 0);

    // 从零位反转一个计数，应当回绕到本圈的 359.96 度。
    turntable_angle_update_delta(-1);
    assert(g_turntable_angle_accumulated_counts == 9999);
    assert(turntable_angle_get_degrees_x100() == 35996);

    // 收到复位命令后，软件角度计数和角度都回到零。
    turntable_angle_init();
    assert(g_turntable_angle_accumulated_counts == 0);
    assert(turntable_angle_get_degrees_x100() == 0);

    assert(stub_disable_global_count != 0U);
    assert(stub_disable_global_count == stub_enable_global_count);

    puts("Turntable angle tests passed.");
    return 0;
}
