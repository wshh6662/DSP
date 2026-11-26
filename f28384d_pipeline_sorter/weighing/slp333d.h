#ifndef SLP333D_H
#define SLP333D_H

#include <stdint.h>

#define SLP333D_RESPONSE_SIZE 9U

typedef struct
{
    uint16_t valid;               /* 最近一次轮询收到并校验通过的净重帧；不代表重量已标定。 */
    uint32_t raw;                /* 最新成功回复的四个数据字节，按大端拼接。 */
    float float_candidate;      /* 同一位模式按 float32 解释，仅供对照已知砝码。 */
    uint16_t rx_length;          /* 最近一轮保存的字节数；超长帧只保留前 9 个。 */
    uint16_t rx_data[SLP333D_RESPONSE_SIZE]; /* 每个元素存一个协议字节。 */
    uint16_t exception_code;    /* 最近一次 Modbus 异常码；非异常回复时为 0。 */
    uint32_t ok_count;
    uint32_t timeout_count;
    uint32_t crc_error_count;
    uint32_t frame_error_count;
    uint32_t exception_count;
    uint32_t uart_error_count;
    uint32_t tx_timeout_count;
} slp333d_watch_t;

extern volatile slp333d_watch_t g_weight_watch;

/* 初始化一次；然后从主循环约每 1 ms 调用 poll。now_ms 需为单调递增的毫秒时基。 */
void slp333d_init(uint32_t now_ms);
void slp333d_poll(uint32_t now_ms);

#endif
