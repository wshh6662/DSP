//#############################################################################
// FILE:   camera_trigger.c
// TITLE:  按每个瓶子的入瓶位置独立计算实测相机触发点
//#############################################################################

#include "camera_trigger.h"

#if CAMERA_TRIGGER_OUTPUT_ENABLED && !defined(CAMERA_TRIGGER_HOST_TEST)
#include "driverlib.h"
#endif

typedef struct
{
    uint32_t previous_position; // 上一次采样位置，用于计算本次位移。
    int32_t travel_count;       // 入瓶后累计净位移，倒退时减少。
    uint16_t target_count;      // 入瓶时锁定的拍照距离，单位：编码器计数。
    uint16_t active;            // 1：等待到达拍照位置；0：空闲槽位。
} camera_trigger_bottle_t;

volatile uint32_t g_camera_trigger_count = 0U;
volatile uint32_t g_camera_trigger_overflow_count = 0U;
volatile uint16_t g_camera_trigger_output_active = 0U;
volatile uint16_t g_camera_trigger_base_counts = CAMERA_TRIGGER_DISTANCE_COUNTS;
volatile uint16_t g_camera_trigger_delay_ms = 0U;
volatile uint16_t g_camera_trigger_actual_target_counts = CAMERA_TRIGGER_DISTANCE_COUNTS;
volatile uint16_t g_camera_trigger_pulse_queue_depth = 0U;
volatile uint32_t g_camera_trigger_pulse_queue_count = 0U;
volatile uint32_t g_camera_trigger_compensation_saturated_count = 0U;

static camera_trigger_bottle_t camera_trigger_bottles[CAMERA_TRIGGER_MAX_PENDING];
static uint16_t camera_trigger_pulse_ticks = 0U;
static uint16_t camera_trigger_gap_ticks = 0U;

static uint16_t camera_trigger_target_from_speed(int32_t speed_rpm_x100)
{
    int64_t forward_rpm_x100 =
        (int64_t)speed_rpm_x100 * CAMERA_TRIGGER_FORWARD_DIRECTION;
    uint16_t base = g_camera_trigger_base_counts;
    uint16_t delay_ms = g_camera_trigger_delay_ms;
    uint64_t advance_counts;

    if ((forward_rpm_x100 <= 0) || (delay_ms == 0U))
    {
        return base;
    }

    // 将延迟期间的转动距离换算成提前量，并四舍五入到整数计数。
    // rpm_x100 * 每圈计数 * delay_ms / (60000 * 100)。
    advance_counts = ((uint64_t)forward_rpm_x100 *
        CAMERA_TRIGGER_COUNTS_PER_REVOLUTION * delay_ms + 3000000ULL) /
        6000000ULL;
    if (advance_counts >= base)
    {
        // 提前量不能超过基准距离，否则减法会下溢；此时目标限制为0。
        g_camera_trigger_compensation_saturated_count++;
        return 0U;
    }
    return (uint16_t)(base - advance_counts);
}

static void camera_trigger_write_output(uint16_t active)
{
    // 这里记录的是逻辑触发状态，不是GPIO电平。
    g_camera_trigger_output_active = active;
#if CAMERA_TRIGGER_OUTPUT_ENABLED && !defined(CAMERA_TRIGGER_HOST_TEST)
    if (active != 0U)
    {
        // 开始触发：GPIO拉低使光耦导通，K0向相机输出+24 V。
        GPIO_writePin(CAMERA_TRIGGER_OUTPUT_GPIO, APP_OUTPUT_ON_LEVEL);
    }
    else
    {
        // 结束触发：GPIO置高关闭光耦，K0释放为开路。
        GPIO_writePin(CAMERA_TRIGGER_OUTPUT_GPIO, APP_OUTPUT_OFF_LEVEL);
    }
#endif
}

static void camera_trigger_start_pulse(void)
{
    camera_trigger_write_output(1U);
    camera_trigger_pulse_ticks = CAMERA_TRIGGER_PULSE_TICKS;
}

static int32_t camera_trigger_wrap_delta(uint32_t current,
                                         uint32_t previous)
{
    int32_t delta = (int32_t)current - (int32_t)previous;

    // 跨过0/9999边界时还原短距离位移；要求相邻采样间位移小于半圈。
    if (delta > (int32_t)(CAMERA_TRIGGER_COUNTS_PER_REVOLUTION / 2U))
    {
        delta -= (int32_t)CAMERA_TRIGGER_COUNTS_PER_REVOLUTION;
    }
    else if (delta < -(int32_t)(CAMERA_TRIGGER_COUNTS_PER_REVOLUTION / 2U))
    {
        delta += (int32_t)CAMERA_TRIGGER_COUNTS_PER_REVOLUTION;
    }
    return delta;
}

void camera_trigger_init(void)
{
    uint16_t index;

#if CAMERA_TRIGGER_OUTPUT_ENABLED && !defined(CAMERA_TRIGGER_HOST_TEST)
    // 先锁存关闭电平，再配置为输出，避免初始化时误触发相机。
    GPIO_setPinConfig(CAMERA_TRIGGER_OUTPUT_PIN_CONFIG);
    GPIO_writePin(CAMERA_TRIGGER_OUTPUT_GPIO, APP_OUTPUT_OFF_LEVEL);
    GPIO_setPadConfig(CAMERA_TRIGGER_OUTPUT_GPIO, GPIO_PIN_TYPE_OD);
    GPIO_setDirectionMode(CAMERA_TRIGGER_OUTPUT_GPIO, GPIO_DIR_MODE_OUT);
#endif

    for (index = 0U; index < CAMERA_TRIGGER_MAX_PENDING; index++)
    {
        camera_trigger_bottles[index].previous_position = 0U;
        camera_trigger_bottles[index].travel_count = 0L;
        camera_trigger_bottles[index].target_count = CAMERA_TRIGGER_DISTANCE_COUNTS;
        camera_trigger_bottles[index].active = 0U;
    }
    g_camera_trigger_count = 0U;
    g_camera_trigger_overflow_count = 0U;
    g_camera_trigger_base_counts = CAMERA_TRIGGER_DISTANCE_COUNTS;
    g_camera_trigger_delay_ms = 0U;
    g_camera_trigger_actual_target_counts = CAMERA_TRIGGER_DISTANCE_COUNTS;
    g_camera_trigger_pulse_queue_depth = 0U;
    g_camera_trigger_pulse_queue_count = 0U;
    g_camera_trigger_compensation_saturated_count = 0U;
    camera_trigger_pulse_ticks = 0U;
    camera_trigger_gap_ticks = 0U;
    camera_trigger_write_output(0U);
}

void camera_trigger_on_bottle(uint32_t encoder_position, int32_t speed_rpm_x100)
{
    uint16_t index;

    for (index = 0U; index < CAMERA_TRIGGER_MAX_PENDING; index++)
    {
        if (camera_trigger_bottles[index].active == 0U)
        {
            camera_trigger_bottles[index].previous_position = encoder_position;
            camera_trigger_bottles[index].travel_count = 0L;
            // 每瓶独立锁定目标，之后修改Watch参数不影响已进入队列的瓶子。
            camera_trigger_bottles[index].target_count =
                camera_trigger_target_from_speed(speed_rpm_x100);
            g_camera_trigger_actual_target_counts =
                camera_trigger_bottles[index].target_count;
            camera_trigger_bottles[index].active = 1U;
            return;
        }
    }
    g_camera_trigger_overflow_count++;
}

void camera_trigger_update_position(uint32_t encoder_position)
{
    uint16_t index;
    camera_trigger_bottle_t *bottle;

    for (index = 0U; index < CAMERA_TRIGGER_MAX_PENDING; index++)
    {
        bottle = &camera_trigger_bottles[index];
        if (bottle->active == 0U)
        {
            continue;
        }

        // 映射为生产前进量；倒退抵消前进，不能取绝对值累计。
        bottle->travel_count += CAMERA_TRIGGER_FORWARD_DIRECTION *
            camera_trigger_wrap_delta(encoder_position, bottle->previous_position);
        bottle->previous_position = encoder_position;

        if (bottle->travel_count >= bottle->target_count)
        {
            bottle->active = 0U;
            g_camera_trigger_count++;
            if ((camera_trigger_pulse_ticks == 0U) &&
                (camera_trigger_gap_ticks == 0U))
            {
                camera_trigger_start_pulse();
            }
            else
            {
                // K0正在输出或等待间隔，先排队，不能把多个瓶子的脉冲合成一个。
                g_camera_trigger_pulse_queue_depth++;
                g_camera_trigger_pulse_queue_count++;
            }
        }
    }
}

void camera_trigger_tick_1ms(void)
{
    if (camera_trigger_pulse_ticks != 0U)
    {
        camera_trigger_pulse_ticks--;
        if (camera_trigger_pulse_ticks == 0U)
        {
            camera_trigger_write_output(0U);
            // 两个触发脉冲之间留出关闭阶段，供相机识别下一次触发沿。
            camera_trigger_gap_ticks = 1U;
        }
    }
    else if (camera_trigger_gap_ticks != 0U)
    {
        camera_trigger_gap_ticks--;
    }
    else if (g_camera_trigger_pulse_queue_depth != 0U)
    {
        g_camera_trigger_pulse_queue_depth--;
        camera_trigger_start_pulse();
    }
}

void camera_trigger_reset_pending(void)
{
    uint16_t index;

    for (index = 0U; index < CAMERA_TRIGGER_MAX_PENDING; index++)
    {
        camera_trigger_bottles[index].active = 0U;
    }
    camera_trigger_pulse_ticks = 0U;
    camera_trigger_gap_ticks = 0U;
    g_camera_trigger_pulse_queue_depth = 0U;
    camera_trigger_write_output(0U);
}
