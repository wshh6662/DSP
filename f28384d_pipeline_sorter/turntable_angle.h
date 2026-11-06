#ifndef TURNTABLE_ANGLE_H
#define TURNTABLE_ANGLE_H

#include <stdint.h>
#include "app_config.h"

#ifdef __cplusplus
extern "C" {
#endif

// 2500 P/R 编码器经 A/B 两相四倍频后，每圈 10000 个计数；角度以 0.01 度返回。

// CCS Watch 变量。
extern volatile int32_t g_turntable_angle_accumulated_counts; // 复位零点后的单圈位置，范围 0～每圈计数减1。

// 把当前软件角度清零。
void turntable_angle_init(void);

// 输入一次编码器带方向计数差，按 app_config.h 的每圈计数循环。
void turntable_angle_update_delta(int32_t count_delta);

// 读取当前单圈角度，单位 0.01 度；范围 0～35995。
int32_t turntable_angle_get_degrees_x100(void);

#ifdef __cplusplus
}
#endif

#endif
