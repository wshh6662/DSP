#ifndef MODBUS_TCP_SERVER_H
#define MODBUS_TCP_SERVER_H

#include "modbus_core.h"

#ifdef __cplusplus
extern "C" {
#endif

// Modbus TCP 最大 ADU：6 字节 MBAP + 253 字节 PDU + 1 字节单元标识。
// HMI 一次读写 120 个 word 时帧长约 252 字节，原值 64 会直接截断。
#define MODBUS_TCP_MAX_ADU_LENGTH       260U

// 把 HMI 可见的寄存器映射（保持寄存器 + 线圈）清零。
// modbus_data 段被链接到 RAMGS0，不在 C 运行时自动清零的范围内，
// 必须在 main() 里、使用寄存器映射之前调用一次，否则首次上电会读到随机值。
void ModbusTcp_ResetStorage(void);

// 将已处理的一次性命令线圈恢复为 OFF，不清除其他线圈。
void ModbusTcp_ClearCoil(uint16_t address);

// 处理一帧完整的 Modbus TCP 请求并生成响应。
//
// request            指向完整请求帧的首字节
// request_length     请求帧字节数，必须 >= 6 + MBAP 中声明的长度
// detection_count    应用层当前检测数量，读 4x-5 / 4x-6 时动态取值
// response           响应缓冲区
// response_capacity  响应缓冲区容量，建议传 MODBUS_TCP_MAX_ADU_LENGTH
// result             可传 0；非 0 时回填请求处理结果
//
// 返回响应字节数。返回 0 表示该帧必须整体丢弃（MBAP 无法解析，例如协议标识非 0、
// 长度字段超出已收字节数）。格式合法但功能码不支持、地址或取值非法的请求一律返回
// 非 0 的 Modbus 异常响应，不会静默丢弃，也不会导致关闭 TCP 连接。
uint16_t ModbusTcp_ProcessRequest(const modbus_octet_t *request,
                                  uint16_t request_length,
                                  uint32_t detection_count,
                                  modbus_octet_t *response,
                                  uint16_t response_capacity,
                                  modbus_tcp_result_t *result);

#ifdef __cplusplus
}
#endif

#endif
