#ifndef CAMERA_RESULT_OUTPUT_H
#define CAMERA_RESULT_OUTPUT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern volatile uint16_t g_camera_buzzer_active; // CCS Watch：1=蜂鸣器脉冲进行中。

// 启动时调用一次：K1/K4 先锁存关闭电平，再配置为输出。
void camera_result_output_init(void);
// 主循环 TCP 接收之后调用：NG 响铃计时、最近结果控制灯色。
void camera_result_output_poll(void);

#ifdef __cplusplus
}
#endif
#endif
