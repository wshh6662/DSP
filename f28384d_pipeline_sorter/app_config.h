#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* 常用参数集中配置。修改后必须重新编译并下载；Watch 变量仍定义在各 .c。
 * 当前目标：F28384D CPU1，CGT 22.6.2.LTS，C2000Ware 26.1，SysConfig 1.28。
 * GPIO 编号与 PIN_CONFIG 必须配套修改，并核对板卡原理图。
 * c2000.syscfg 管理的 eQEP、SPI、时钟仍需同步修改，不能只修改本文件。
 * 当前算法固定 1 ms 时基，不支持在此填写 0.1/0.2 ms；亚毫秒脉冲需另改定时实现。
 */

/* 编码器：2500 线，A/B 四倍频。改变线数后同步修改 SysConfig 的最大位置值为总计数-1。
 * 工位数 48 是机械参数，不参与当前触发判定；当前光电确认进入即触发。
 */
#define APP_ENCODER_LINES 2500L /* 编码器每圈线数；修改后同步调整 eQEP 最大位置值。 */
#define APP_ENCODER_DECODE_FACTOR 4L /* A/B 解码倍频；须与实际 eQEP 解码方式一致。 */
#define APP_ENCODER_COUNTS_PER_REV (APP_ENCODER_LINES * APP_ENCODER_DECODE_FACTOR) /* 每圈总计数，由线数 × 倍频得出，不用单独修改。 */
#define APP_TURNTABLE_STATIONS 48U /* 转台每圈工位数，仅作机械参数记录，不参与触发。 */

/* 相机 K0：GPIO 低导通输出 +24V，高关闭为开路；默认光电入瓶立即触发，脉宽单位 ms。 */
#ifndef CAMERA_TRIGGER_OUTPUT_ENABLED
#define CAMERA_TRIGGER_OUTPUT_ENABLED 1U /* K0 硬件输出开关：1 输出脉冲，0 禁止输出。 */
#endif
#ifndef CAMERA_TRIGGER_OUTPUT_GPIO
#define CAMERA_TRIGGER_OUTPUT_GPIO 0U /* 相机触发端 K0 对应的 GPIO 编号。 */
#endif
#ifndef CAMERA_TRIGGER_OUTPUT_PIN_CONFIG
#define CAMERA_TRIGGER_OUTPUT_PIN_CONFIG GPIO_0_GPIO0 /* K0 的 PinMux；换 GPIO 时与上一项配套修改。 */
#endif
#ifndef CAMERA_TRIGGER_COUNTS_PER_REVOLUTION
#define CAMERA_TRIGGER_COUNTS_PER_REVOLUTION APP_ENCODER_COUNTS_PER_REV /* 触发位置计算使用的每圈计数，跟随编码器配置。 */
#endif
#ifndef CAMERA_TRIGGER_FORWARD_DIRECTION
#define CAMERA_TRIGGER_FORWARD_DIRECTION 1L /* 生产正向：计数递增填 1，计数递减填 -1。 */
#endif
#ifndef CAMERA_TRIGGER_DISTANCE_COUNTS
#define CAMERA_TRIGGER_DISTANCE_COUNTS 0U /* 光电检测到物品后到拍照位置的基准距离（编码器计数）；0 为立即触发。 */
#endif
#ifndef CAMERA_TRIGGER_PULSE_TICKS
#define CAMERA_TRIGGER_PULSE_TICKS 5U /* K0 导通脉宽，每 tick 为 1 ms；5 表示 5 ms，不是曝光时间。 */
#endif
#ifndef CAMERA_TRIGGER_MAX_PENDING
#define CAMERA_TRIGGER_MAX_PENDING 8U /* 可同时跟踪的待到达拍照位置的物品数上限。 */
#endif

/* 编码器测速：Timer0 固定 1ms，10ms 采样，5 次组成 50ms 窗口。 */
#ifndef TURNTABLE_SPEED_COUNTS_PER_REVOLUTION
#define TURNTABLE_SPEED_COUNTS_PER_REVOLUTION APP_ENCODER_COUNTS_PER_REV /* 转速换算使用的每圈计数，跟随编码器配置。 */
#endif
#ifndef TURNTABLE_SPEED_COUNTS_ROLLOVER
#define TURNTABLE_SPEED_COUNTS_ROLLOVER APP_ENCODER_COUNTS_PER_REV /* 位置回绕周期（计数），应等于 eQEP 最大位置值 + 1。 */
#endif
#ifndef TURNTABLE_SPEED_COUNTS_ROLLOVER_HALF
#define TURNTABLE_SPEED_COUNTS_ROLLOVER_HALF (APP_ENCODER_COUNTS_PER_REV / 2L) /* 判断跨零回绕的半圈阈值（计数）；无需单独修改。 */
#endif
#ifndef TURNTABLE_TIMER_TICK_FREQUENCY_HZ
#define TURNTABLE_TIMER_TICK_FREQUENCY_HZ 1000U /* Timer0 固定时基（Hz），1000 对应 1 ms，勿单改。 */
#endif
#ifndef TURNTABLE_ENCODER_SAMPLE_INTERVAL_TICKS
#define TURNTABLE_ENCODER_SAMPLE_INTERVAL_TICKS 10U /* 测速的位置采样间隔（1 ms/tick）；10 表示 10 ms。 */
#endif
#ifndef TURNTABLE_ENCODER_SAMPLE_FREQUENCY_HZ
#define TURNTABLE_ENCODER_SAMPLE_FREQUENCY_HZ (TURNTABLE_TIMER_TICK_FREQUENCY_HZ / TURNTABLE_ENCODER_SAMPLE_INTERVAL_TICKS) /* 测速采样频率（Hz），由 Timer0 频率和采样间隔推导。 */
#endif
#ifndef TURNTABLE_SPEED_SAMPLES_PER_WINDOW
#define TURNTABLE_SPEED_SAMPLES_PER_WINDOW 5U /* 每次测速累计的样本数；默认 5 × 10 ms = 50 ms。 */
#endif

/* 角度模块与测速共享每圈计数，角度返回单位 0.01 度。 */
#ifndef TURNTABLE_ANGLE_COUNTS_PER_REVOLUTION
#define TURNTABLE_ANGLE_COUNTS_PER_REVOLUTION APP_ENCODER_COUNTS_PER_REV /* 角度换算使用的每圈计数，跟随编码器配置。 */
#endif

/* 光电 IN0：GPIO26，当前固定低有效、1ms 同步采样，无软件消抖延时。 */
#ifndef PHOTOELECTRIC_SENSOR_GPIO
#define PHOTOELECTRIC_SENSOR_GPIO 26U /* 光电传感器 IN0 对应的 GPIO 编号；当前固定低有效。 */
#endif

/* TCP 服务端：socket 编号；监听端口；周期上报的轮询次数（主循环约1ms，非精确定时）。 */
#ifndef PHOTOELECTRIC_TCP_SOCKET
#define PHOTOELECTRIC_TCP_SOCKET 0U /* W5500 服务端使用的硬件 socket 编号（0～7）。 */
#endif
#ifndef PHOTOELECTRIC_TCP_PORT
#define PHOTOELECTRIC_TCP_PORT 2000U /* DSP 的 TCP 监听端口；修改后同步改上位机目标端口。 */
#endif
#ifndef PHOTOELECTRIC_TCP_SEND_PERIOD_TICKS
#define PHOTOELECTRIC_TCP_SEND_PERIOD_TICKS 1000U /* 定期上报的主循环次数；1000 轮约 1 s，并非精确定时。 */
#endif

/* RS485：8N1，SCIB GPIO54/55；方向引脚；空闲轮询帧间隔；HMI 命令线圈为零基地址。 */
#ifndef APP_RS485_WEIGHING_TEST
#define APP_RS485_WEIGHING_TEST 1U /* 0：保留原 HMI；1：独占 SCIB 只读称重器，切换前先断开 HMI 的 A/B。 */
#endif
#ifndef RS485_MODBUS_BAUD_RATE
#define RS485_MODBUS_BAUD_RATE 115200U /* RS485 串口波特率；必须与 HMI / 上位机一致。 */
#endif
/* 修改波特率后，FRAME_GAP_POLLS 必须满足 RTU 帧间隔，且串口双方必须一致。
 * 8N1 共10位；尾字节等待按波特率换算并保留13us裕量，默认100us。
 */
#define RS485_MODBUS_TX_TAIL_US ((10000000UL + RS485_MODBUS_BAUD_RATE - 1UL) / RS485_MODBUS_BAUD_RATE + 13UL) /* RS485 发完最后一个字节后切回接收前的等待时间（µs），由波特率推导。 */
#ifndef RS485_MODBUS_SLAVE_ADDRESS
#define RS485_MODBUS_SLAVE_ADDRESS 1U /* DSP 的 Modbus RTU 从站地址（1～247），须与主站请求一致。 */
#endif
#ifndef RS485_MODBUS_DIRECTION_PIN
#define RS485_MODBUS_DIRECTION_PIN 133U /* RS485 收发方向控制 GPIO；须与下方 PinMux 配套修改。 */
#endif
#define RS485_MODBUS_DIRECTION_PIN_CONFIG GPIO_133_GPIO133 /* 与方向引脚配套修改。 */
#ifndef RS485_MODBUS_TX_ENABLE_LEVEL
#define RS485_MODBUS_TX_ENABLE_LEVEL 1U /* RS485 发送时方向引脚输出的电平，按收发器接线设置。 */
#endif
#ifndef RS485_MODBUS_RX_ENABLE_LEVEL
#define RS485_MODBUS_RX_ENABLE_LEVEL 0U /* RS485 接收时方向引脚输出的电平，按收发器接线设置。 */
#endif
#ifndef RS485_MODBUS_FRAME_GAP_POLLS
#define RS485_MODBUS_FRAME_GAP_POLLS 2U /* 接收后判定一帧结束所需的连续空闲轮询次数；改波特率时核对。 */
#endif
#ifndef RS485_MODBUS_COUNT_RESET_COIL_ADDRESS
#define RS485_MODBUS_COUNT_RESET_COIL_ADDRESS 82U /* HMI 请求清零光电计数的线圈地址（零基）。 */
#endif
#ifndef RS485_MODBUS_QUEUE_RESET_COIL_ADDRESS
#define RS485_MODBUS_QUEUE_RESET_COIL_ADDRESS 86U /* HMI 队列复位请求的线圈地址（零基）；当前只清请求，不清队列。 */
#endif
#ifndef RS485_MODBUS_ALARM_CLEAR_COIL_ADDRESS
#define RS485_MODBUS_ALARM_CLEAR_COIL_ADDRESS 87U /* HMI 报警清除请求的线圈地址（零基）；当前只清请求，不改报警输出。 */
#endif

/* 网络地址：静态 IP，不要求上位机固定地址，但必须路由可达。 */
#define APP_TCP_MAC {0x00U, 0x08U, 0xDCU, 0x11U, 0x22U, 0x33U} /* W5500 的 MAC 地址；同一网络中的设备不可重复。 */
#define APP_TCP_IP {192U, 168U, 1U, 60U} /* DSP 的静态 IPv4 地址；修改后同步改上位机目标 IP。 */
#define APP_TCP_MASK {255U, 255U, 255U, 0U} /* DSP 的 IPv4 子网掩码，按现场网段设置。 */
#define APP_TCP_GATEWAY {192U, 168U, 1U, 1U} /* DSP 的 IPv4 默认网关，用于跨网段通信。 */
#define NETWORK_RETRY_TICKS 1000U /* 初始化失败重试，约1000轮主循环。 */

/* 输出：修改引脚必须同时修改 PIN_CONFIG；低导通、高开路为当前板卡电气约定。 */
#define APP_BUZZER_GPIO 1U /* 蜂鸣器端子 K1 对应的 GPIO 编号。 */
#define APP_BUZZER_PIN_CONFIG GPIO_1_GPIO1 /* 蜂鸣器输出 PinMux；换 GPIO 时与上一项配套修改。 */
#define APP_LAMP_GPIO 4U /* 报警灯端子 K4 对应的 GPIO 编号。 */
#define APP_LAMP_PIN_CONFIG GPIO_4_GPIO4 /* 报警灯输出 PinMux；换 GPIO 时与上一项配套修改。 */
#define APP_UNUSED_K3_GPIO 3U /* 不再自动循环，上电关闭。 */
#define APP_UNUSED_K3_PIN_CONFIG GPIO_3_GPIO3 /* 备用 K3 输出的 PinMux；与上方 K3 GPIO 配套。 */
#define APP_OUTPUT_ON_LEVEL 0U  /* DSP引脚低有效，不是端子电压。 */
#define APP_OUTPUT_OFF_LEVEL 1U /* 当前源型输出关闭为开路，不主动拉到0V。 */
#define CAMERA_BUZZER_DURATION_TICKS 500U /* 每次不良重新计时，ms。 */

/* 光电遮挡宽度估算速度：原标定35mm物宽、120mm半径；不是编码器测速参数。
 * 钉子尺寸不同应重新标定；当前保留原值，不改变计数/拍照触发。
 */
#define PHOTOELECTRIC_RPM_X100_MS_NUMERATOR 278521U /* 按光电遮挡时长估算转速的标定系数，不影响编码器测速。 */
#define PHOTOELECTRIC_SPEED_STALE_MS 2000U /* 光电测速结果的超时时间（ms）；超时后速度归零。 */

#if APP_ENCODER_LINES <= 0 || APP_ENCODER_COUNTS_PER_REV > 65535L
#error Invalid_encoder_counts
#endif
#if APP_ENCODER_DECODE_FACTOR <= 0 || TURNTABLE_SPEED_COUNTS_PER_REVOLUTION <= 0
#error Invalid_encoder_resolution
#endif
#if TURNTABLE_ENCODER_SAMPLE_INTERVAL_TICKS < 1 || TURNTABLE_SPEED_SAMPLES_PER_WINDOW < 1
#error Invalid_speed_sample_window
#endif
#if PHOTOELECTRIC_TCP_SOCKET > 7U
#error Invalid_W5500_socket
#endif
#if RS485_MODBUS_BAUD_RATE == 0
#error Invalid_serial_baud_rate
#endif
#if CAMERA_TRIGGER_PULSE_TICKS < 1 || CAMERA_TRIGGER_PULSE_TICKS > 65535U
#error Camera_pulse_requires_integer_milliseconds_in_range_1_to_65535
#endif
#if CAMERA_TRIGGER_MAX_PENDING < 1 || CAMERA_TRIGGER_MAX_PENDING > 65535U
#error Invalid_camera_queue_capacity
#endif
#if CAMERA_TRIGGER_FORWARD_DIRECTION != 1L && CAMERA_TRIGGER_FORWARD_DIRECTION != -1L
#error Camera_direction_must_be_plus_or_minus_one
#endif
#if TURNTABLE_TIMER_TICK_FREQUENCY_HZ != 1000U
#error Application_requires_fixed_1ms_timebase
#endif
#if RS485_MODBUS_SLAVE_ADDRESS < 1 || RS485_MODBUS_SLAVE_ADDRESS > 247
#error Invalid_Modbus_slave_address
#endif

#endif
