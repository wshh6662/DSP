#ifndef SLP333D_CONFIG_H
#define SLP333D_CONFIG_H

/* 传感器：厂家快速指南的默认参数，串口固定 8N1。 */
#define SLP333D_BAUD_RATE 9600UL          /* RS485 波特率，与传感器一致。 */
#define SLP333D_NODE_ID 15U              /* Modbus RTU 从站地址（十进制）。 */
#define SLP333D_NET_WEIGHT_REGISTER 1002U /* 净重起始地址（零基）；读两个寄存器。 */
#define SLP333D_POLL_MS 500UL            /* 两次查询之间的最少等待时间（ms）。 */
#define SLP333D_REPLY_TIMEOUT_MS 200UL   /* 切回接收后的响应超时（ms）。 */
#define SLP333D_TX_TIMEOUT_MS 50UL      /* 等待发送结束的保护超时（ms）。 */
#define SLP333D_FRAME_IDLE_MS 5UL       /* 9600 下的收帧静默时间；换波特率须核对。 */

/* 当前 DSP 板的 SCI2/SCIB，不能和 HMI 驱动同时占用。 */
#define SLP333D_SCI_BASE SCIB_BASE        /* 板载 RS485 对应的 SCI 外设。 */
#define SLP333D_TX_PIN 54U               /* SCI TX GPIO；与 TX Mux 配套。 */
#define SLP333D_RX_PIN 55U               /* SCI RX GPIO；与 RX Mux 配套。 */
#define SLP333D_DE_PIN 133U              /* RS485 方向 GPIO；与 DE Mux 配套。 */
#define SLP333D_TX_MUX GPIO_54_SCIB_TX    /* SCI TX PinMux。 */
#define SLP333D_RX_MUX GPIO_55_SCIB_RX    /* SCI RX PinMux。 */
#define SLP333D_DE_MUX GPIO_133_GPIO133   /* RS485 方向 PinMux。 */
#define SLP333D_TX_LEVEL 1U              /* 使能 RS485 发送的方向电平。 */
#define SLP333D_RX_LEVEL 0U              /* 使能 RS485 接收的方向电平。 */

#if SLP333D_NODE_ID < 1U || SLP333D_NODE_ID > 247U || SLP333D_NET_WEIGHT_REGISTER > 65534U
#error Invalid_SLP333D_Modbus_address
#endif

#endif
