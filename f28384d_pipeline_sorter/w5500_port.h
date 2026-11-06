#ifndef W5500_PORT_H
#define W5500_PORT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Board_init() 已配置 SPI/CS/RESET 后调用；移植时修改本模块的板级访问。
// 硬复位等待 100+500 ms，给指定 socket 分配 TX/RX 各 16 KB。
// 返回 0=成功，-1=参数/芯片初始化失败，-2=版本不符；其他值为网络配置错误。
int32_t w5500_port_init(uint16_t socket_index, volatile uint16_t *version);

#ifdef __cplusplus
}
#endif
#endif
