#include "driverlib.h"
#include "app_config.h"
#include "camera_result.h"
#include "camera_result_output.h"
#include "turntable_speed.h"

volatile uint16_t g_camera_buzzer_active = 0U;

void camera_result_output_init(void)
{
    // K1/K4隔离源型输出：GPIO低导通，高关闭。先锁存关闭值再使能输出。
    GPIO_setPinConfig(APP_BUZZER_PIN_CONFIG);
    GPIO_setPinConfig(APP_LAMP_PIN_CONFIG);
    GPIO_writePin(APP_BUZZER_GPIO, APP_OUTPUT_OFF_LEVEL);
    GPIO_writePin(APP_LAMP_GPIO, APP_OUTPUT_OFF_LEVEL);
    GPIO_setPadConfig(APP_BUZZER_GPIO, GPIO_PIN_TYPE_OD);
    GPIO_setPadConfig(APP_LAMP_GPIO, GPIO_PIN_TYPE_OD);
    GPIO_setDirectionMode(APP_BUZZER_GPIO, GPIO_DIR_MODE_OUT);
    GPIO_setDirectionMode(APP_LAMP_GPIO, GPIO_DIR_MODE_OUT);
}

void camera_result_output_poll(void)
{
    static uint32_t applied_result_count = 0U;
    static uint32_t applied_bad_count = 0U;
    static uint32_t buzzer_start_tick = 0U;
    uint32_t result_count = g_camera_inspection_result_count;
    uint32_t bad_count = g_camera_inspection_bad_count;
    uint32_t now = turntable_speed_get_tick_count();
    uint16_t result = g_camera_inspection_result;

    // 每条新不良重新计时；同批次后续良品不能取消蜂鸣器脉冲。
    if (bad_count != applied_bad_count)
    {
        applied_bad_count = bad_count;
        buzzer_start_tick = now;
        g_camera_buzzer_active = 1U;
        GPIO_writePin(APP_BUZZER_GPIO, APP_OUTPUT_ON_LEVEL); // K1送+24V：蜂鸣器响。
    }
    // 无符号减法兼容时基回绕；即使无新报文也检查关闭期限。
    if ((g_camera_buzzer_active != 0U) &&
        ((uint32_t)(now - buzzer_start_tick) >= CAMERA_BUZZER_DURATION_TICKS))
    {
        GPIO_writePin(APP_BUZZER_GPIO, APP_OUTPUT_OFF_LEVEL); // K1开路：须验证设备输入能可靠识别为静音。
        g_camera_buzzer_active = 0U;
    }
    if (result_count != applied_result_count)
    {
        applied_result_count = result_count;
        if (result == CAMERA_INSPECTION_GOOD)
        {
            GPIO_writePin(APP_LAMP_GPIO, APP_OUTPUT_ON_LEVEL); // K4送+24V：目标为绿灯。
        }
        else if (result == CAMERA_INSPECTION_BAD)
        {
            GPIO_writePin(APP_LAMP_GPIO, APP_OUTPUT_OFF_LEVEL); // K4开路：目标为红灯，须验证设备下拉。
        }
    }
    // 最近结果保持到下一条有效帧；TCP重连只清解析半帧，不改变当前输出。
}
