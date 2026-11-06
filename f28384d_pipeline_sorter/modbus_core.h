#ifndef MODBUS_CORE_H
#define MODBUS_CORE_H

#include <stdint.h>

// 每个元素表示一个网络 8-bit octet；C28x 的 char 实际为 16 位。
// 长度参数均为 octet 数，不用 sizeof(struct) 组帧。
typedef unsigned char modbus_octet_t;

#ifdef __cplusplus
extern "C" {
#endif

#define MODBUS_MAX_PDU_LENGTH 253U

// 提供给 HMI 的通用寄存器映射，全部使用静态数组，不使用 malloc。
// EasyBuilder 的 4x-1 对应协议地址 0，0x-1 对应协议线圈地址 0。
#define MODBUS_HOLDING_REGISTER_COUNT   2048U
#define MODBUS_COIL_COUNT               2048U

// 检测数量按 32 位发布：EasyBuilder 4x-5 读低字（协议地址 4），4x-6 读高字（地址 5）。
#define MODBUS_DETECTION_LOW_ADDRESS    4U
#define MODBUS_DETECTION_HIGH_ADDRESS   5U

// 本服务器支持的功能码。
#define MODBUS_FC_READ_COILS                0x01U
#define MODBUS_FC_READ_HOLDING_REGISTERS    0x03U
#define MODBUS_FC_WRITE_SINGLE_COIL         0x05U
#define MODBUS_FC_WRITE_SINGLE_REGISTER     0x06U
#define MODBUS_FC_WRITE_MULTIPLE_COILS      0x0FU
#define MODBUS_FC_WRITE_MULTIPLE_REGISTERS  0x10U

// Modbus 异常码。
#define MODBUS_EXCEPTION_ILLEGAL_FUNCTION   0x01U
#define MODBUS_EXCEPTION_ILLEGAL_ADDRESS    0x02U
#define MODBUS_EXCEPTION_ILLEGAL_VALUE      0x03U

// 处理结果供应用层判断写操作是否成功及其地址范围（例如计数清零线圈）。
typedef struct {
    modbus_octet_t function;       // 请求中的功能码，未识别时也照原值记录
    modbus_octet_t exception_code; // 0 表示正常响应
    uint16_t write_address;    // 仅 FC05/06/0F/10 有效
    uint16_t write_quantity;   // 仅 FC05/06/0F/10 有效
} modbus_result_t;


// 兼容原有调用者；新模块使用与传输方式无关的 modbus_result_t。
typedef modbus_result_t modbus_tcp_result_t;

// 启动时显式清零 RAMGS0 的 modbus_data 存储区。
void ModbusCore_ResetStorage(void);
void ModbusCore_ClearCoil(uint16_t address);
void ModbusCore_ClearResult(modbus_result_t *result);

// PDU 从功能码开始，不含 TCP MBAP、RTU 站号或 CRC。
// 返回响应 PDU 长度，0=无法处理/容量不足；写操作可能已执行，检查 result。
// request/response 可相同；每个元素只使用低 8 位。非重入，请在同一主循环调用。
uint16_t ModbusCore_ProcessPdu(const modbus_octet_t *request,
                              uint16_t request_length,
                              uint32_t detection_count,
                              modbus_octet_t *response,
                              uint16_t response_capacity,
                              modbus_result_t *result);

#ifdef __cplusplus
}
#endif
#endif
