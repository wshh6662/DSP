//#############################################################################
// FILE:   turntable_speed.c
// TITLE:  F28384D 转盘转速 M 法测量（CPU Timer0 1 ms 时基）
//#############################################################################
//
// M 法测速原理：
//   1. CPU Timer0 每 1 ms 读取一次 EQEP_getPosition(myEQEP3_BASE) 定位相机；
//      每 10 个 tick（即 10 ms）才把该位置计入一次 M 法测速采样；
//   2. 本次位置减上次位置得到带方向的计数差 delta，并处理 0～9999 回绕；
//   3. 连续 5 次 10 ms 的 delta 累加成一个 50 ms 测速窗口，累加值就是 M；
//   4. rpm = 60 × M / (10000 × 0.05) = M × 0.12。
//
// 1 ms 时基用于及时采样光电输入；编码器的采样率、M 法窗口长度和计算方式都没有变。
//
// 主用百分之一 rpm 的定点整数表示转速，中断里只做整数乘除，浮点值仅用于 CCS Watch：
//   speed_rpm_x100 = M × 12
//   例：M = 100   -> 1200   ->  12.00 rpm
//       M = -100  -> -1200  -> -12.00 rpm（负号表示反转）
//       M = 0     -> 0      ->   0.00 rpm
//
// 测速窗口长度只由 Timer0 决定，和主循环里的 TCP 轮询、DEVICE_DELAY_US 无关，
// 所以 W5500 收发造成的周期抖动不会污染测速结果。
//
// 这个 1 ms 中断同时是另外几个模块的时基：
//   photoelectric_sensor.c  刷新光电上升沿/下降沿
//   turntable_angle.c       由编码器计数差计算复位零点后的单圈实时角度
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "board.h"
#include "camera_trigger.h"
#include "photoelectric_sensor.h"
#include "turntable_angle.h"
#include "turntable_speed.h"

// ---- CCS Watch 变量 ----
volatile uint32_t g_turntable_encoder_position = 0U;       // 当前读取的编码器 3 位置，范围 0～9999
volatile uint32_t g_turntable_previous_position = 0U;      // 上一次 10 ms 采样的位置，范围 0～9999
volatile int32_t  g_turntable_sample_delta = 0;            // 最近一次 10 ms 采样的带方向计数差
volatile int32_t  g_turntable_accumulated_count = 0;       // 当前 50 ms 窗口内已累计的计数增量
volatile int32_t  g_turntable_speed_count_m = 0;           // 最近一个 50 ms 测速窗口内的 M 值
volatile int32_t  g_turntable_speed_rpm_x100 = 0;          // 带方向转速，单位 0.01 rpm
volatile float    g_turntable_speed_rpm = 0.0f;            // 便于 CCS Watch 观察的浮点 rpm 值
volatile uint32_t g_turntable_speed_update_count = 0U;     // 已完成的 50 ms 测速计算次数
volatile uint32_t g_turntable_timer_interrupt_count = 0U;  // Timer0 中断累计次数，1 ms 加一
volatile int32_t  g_turntable_revolution_count = 0;
volatile int64_t  g_turntable_total_counts = 0;
volatile int64_t  g_turntable_last_photo_total_counts = 0;
volatile uint32_t g_turntable_photo_interval_ms = 0U;
volatile int64_t  g_turntable_photo_interval_counts = 0;

static uint32_t turntable_previous_1ms_position = 0U;
static uint32_t turntable_last_photo_tick = 0U;
static uint16_t turntable_has_photo_event = 0U;

// 当前 50 ms 窗口内已经完成的 10 ms 采样次数。
static uint16_t turntable_window_sample_count = 0U;

// 1 ms 时基到 10 ms 编码器采样的分频计数。
static uint16_t turntable_encoder_sample_divider = 0U;

// 1 ms 定时周期对应的 CPU Timer0 计数值。
// DEVICE_SYSCLK_FREQ = 200 MHz，预分频为 0，所以 1 ms 需要 200000 个 SYSCLK；
// 计数器从周期值递减到 0 再重载，所以 PRD 写 200000 - 1。
#define TURNTABLE_SPEED_TIMER_PERIOD_COUNT \
    ((DEVICE_SYSCLK_FREQ / TURNTABLE_TIMER_TICK_FREQUENCY_HZ) - 1U)

// 把本次位置与上次位置之差换算成带方向的计数增量。
// QPOSCNT 在 0～9999 之间循环：正转跨零得到很大的负数，反转跨零得到很大的正数，
// 超过半个计数周期就认为发生了回绕，加减一个 10000 换回真正的位移。
int32_t turntable_speed_wrap_delta(uint32_t current_position,
                                   uint32_t previous_position)
{
    int32_t delta = (int32_t)current_position - (int32_t)previous_position;

    if (delta > TURNTABLE_SPEED_COUNTS_ROLLOVER_HALF)
    {
        delta -= TURNTABLE_SPEED_COUNTS_ROLLOVER;
    }
    else if (delta < -TURNTABLE_SPEED_COUNTS_ROLLOVER_HALF)
    {
        delta += TURNTABLE_SPEED_COUNTS_ROLLOVER;
    }

    return delta;
}

// rpm = 60 × M / (10000 × 0.05) = M × 0.12
// rpm × 100 = M × 12
int32_t turntable_speed_rpm_x100_from_count(int32_t count_m)
{
    return (int32_t)((int64_t)count_m * 6000LL *
        TURNTABLE_TIMER_TICK_FREQUENCY_HZ /
        ((int64_t)TURNTABLE_SPEED_COUNTS_PER_REVOLUTION *
         TURNTABLE_ENCODER_SAMPLE_INTERVAL_TICKS *
         TURNTABLE_SPEED_SAMPLES_PER_WINDOW));
}

// 推进一次 10 ms 采样：算 delta、累加 M，满 5 次就发布一次转速。
static void turntable_speed_sample_position(uint32_t current_position)
{
    int32_t delta;

    g_turntable_encoder_position = current_position;

    delta = turntable_speed_wrap_delta(current_position,
                                       g_turntable_previous_position);
    g_turntable_previous_position = current_position;
    g_turntable_sample_delta = delta;

    // 把带方向的计数差交给单圈角度模块。
    turntable_angle_update_delta(delta);

    g_turntable_accumulated_count += delta;
    turntable_window_sample_count++;

    if (turntable_window_sample_count >= TURNTABLE_SPEED_SAMPLES_PER_WINDOW)
    {
        // 50 ms 窗口结束：锁定 M，换算转速，然后清零累计值开始下一个窗口。
        g_turntable_speed_count_m = g_turntable_accumulated_count;
        g_turntable_speed_rpm_x100 =
            turntable_speed_rpm_x100_from_count(g_turntable_speed_count_m);
        g_turntable_speed_rpm =
            (float)g_turntable_speed_rpm_x100 * 0.01f;
        g_turntable_speed_update_count++;

        g_turntable_accumulated_count = 0;
        turntable_window_sample_count = 0U;
    }
}

// Timer0 中断服务函数：1 ms 时基。
//   每 1 ms ：刷新光电边沿；
//   每 1 ms 读一次编码器用于相机位置判断；
//   每 10 ms 才采样进 M 法测速窗口并更新单圈角度。
// 中断内不做 TCP 发送、字符串拼接或浮点格式化。
TURNTABLE_SPEED_ISR void turntable_speed_timer_isr(void)
{
    uint32_t position = EQEP_getPosition(myEQEP3_BASE);
    int32_t raw_delta = (int32_t)position - (int32_t)turntable_previous_1ms_position;

    g_turntable_timer_interrupt_count++;
    if (raw_delta < -TURNTABLE_SPEED_COUNTS_ROLLOVER_HALF)
    {
        g_turntable_revolution_count++;
    }
    else if (raw_delta > TURNTABLE_SPEED_COUNTS_ROLLOVER_HALF)
    {
        g_turntable_revolution_count--;
    }
    g_turntable_total_counts +=
        turntable_speed_wrap_delta(position, turntable_previous_1ms_position);
    turntable_previous_1ms_position = position;

    // 光电入瓶沿在同一次中断内锁存编码器位置，避免主循环延迟。
    camera_trigger_tick_1ms();
    if (photoelectric_sensor_update() != 0U)
    {
        if (turntable_has_photo_event != 0U)
        {
            g_turntable_photo_interval_ms =
                g_turntable_timer_interrupt_count - turntable_last_photo_tick;
            g_turntable_photo_interval_counts =
                g_turntable_total_counts - g_turntable_last_photo_total_counts;
        }
        g_turntable_last_photo_total_counts = g_turntable_total_counts;
        turntable_last_photo_tick = g_turntable_timer_interrupt_count;
        turntable_has_photo_event = 1U;
        camera_trigger_on_bottle(position, g_turntable_speed_rpm_x100);
    }
    camera_trigger_update_position(position);

    // 编码器仍然每 10 ms 采样一次，M 法窗口与精度保持不变。
    turntable_encoder_sample_divider++;
    if (turntable_encoder_sample_divider >=
        TURNTABLE_ENCODER_SAMPLE_INTERVAL_TICKS)
    {
        turntable_encoder_sample_divider = 0U;

        turntable_speed_sample_position(position);
    }

    // Timer0 属于 PIE 第 1 组（INT1.7）。
    CPUTimer_clearOverflowFlag(CPUTIMER0_BASE);
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);
}

void turntable_speed_init(void)
{
    // 用当前位置建立基准，上电后的第一次采样不会被当成一大段位移。
    g_turntable_encoder_position = EQEP_getPosition(myEQEP3_BASE);
    g_turntable_previous_position = g_turntable_encoder_position;
    g_turntable_sample_delta = 0;
    g_turntable_accumulated_count = 0;
    g_turntable_speed_count_m = 0;
    g_turntable_speed_rpm_x100 = 0;
    g_turntable_speed_rpm = 0.0f;
    g_turntable_speed_update_count = 0U;
    g_turntable_timer_interrupt_count = 0U;
    g_turntable_revolution_count = 0;
    g_turntable_total_counts = 0;
    g_turntable_last_photo_total_counts = 0;
    g_turntable_photo_interval_ms = 0U;
    g_turntable_photo_interval_counts = 0;
    turntable_previous_1ms_position = g_turntable_encoder_position;
    turntable_last_photo_tick = 0U;
    turntable_has_photo_event = 0U;
    turntable_window_sample_count = 0U;
    turntable_encoder_sample_divider = 0U;

    // CPU Timer0：预分频 0，周期 1 ms（1000 Hz），仿真时自由运行。
    // 这里用 Driverlib 直接配置，不动 SysConfig 里的 eQEP3 配置。
    CPUTimer_stopTimer(CPUTIMER0_BASE);
    CPUTimer_setPreScaler(CPUTIMER0_BASE, 0U);
    CPUTimer_setPeriod(CPUTIMER0_BASE, TURNTABLE_SPEED_TIMER_PERIOD_COUNT);
    CPUTimer_setEmulationMode(CPUTIMER0_BASE,
                              CPUTIMER_EMULATIONMODE_RUNFREE);
    CPUTimer_reloadTimerCounter(CPUTIMER0_BASE);
    CPUTimer_clearOverflowFlag(CPUTIMER0_BASE);

    Interrupt_register(INT_TIMER0, turntable_speed_timer_isr);

    CPUTimer_enableInterrupt(CPUTIMER0_BASE);
    Interrupt_enable(INT_TIMER0);
    CPUTimer_startTimer(CPUTIMER0_BASE);
}

int32_t turntable_speed_get_rpm_x100(void)
{
    int32_t snapshot;
    bool interrupts_were_disabled;

    // 极短临界区：复制完 32 位转速立刻恢复中断，避免 ISR 更新时读到半新半旧的值。
    interrupts_were_disabled = Interrupt_disableGlobal();
    snapshot = g_turntable_speed_rpm_x100;
    // 返回值为原先的中断屏蔽状态，只恢复本次关闭的中断。
    if (interrupts_were_disabled == false)
    {
        (void)Interrupt_enableGlobal();
    }

    return snapshot;
}

uint32_t turntable_speed_get_tick_count(void)
{
    uint32_t snapshot;
    bool interrupts_were_disabled;

    interrupts_were_disabled = Interrupt_disableGlobal();
    snapshot = g_turntable_timer_interrupt_count;
    if (interrupts_were_disabled == false)
    {
        (void)Interrupt_enableGlobal();
    }
    return snapshot;
}

void turntable_speed_reset_encoder3(void)
{
    bool interrupts_were_disabled;

    interrupts_were_disabled = Interrupt_disableGlobal();

    // 硬件位置与所有依赖上一采样点的软件状态必须在同一临界区清零。
    EQEP_setPosition(myEQEP3_BASE, 0U);
    g_turntable_encoder_position = 0U;
    g_turntable_previous_position = 0U;
    g_turntable_sample_delta = 0;
    g_turntable_accumulated_count = 0;
    g_turntable_speed_count_m = 0;
    g_turntable_speed_rpm_x100 = 0;
    g_turntable_speed_rpm = 0.0f;
    g_turntable_revolution_count = 0;
    g_turntable_total_counts = 0;
    g_turntable_last_photo_total_counts = 0;
    g_turntable_photo_interval_ms = 0U;
    g_turntable_photo_interval_counts = 0;
    turntable_previous_1ms_position = 0U;
    turntable_last_photo_tick = 0U;
    turntable_has_photo_event = 0U;
    turntable_window_sample_count = 0U;
    turntable_encoder_sample_divider = 0U;
    camera_trigger_reset_pending();
    turntable_angle_init();

    if (interrupts_were_disabled == false)
    {
        (void)Interrupt_enableGlobal();
    }
}
