#include "modbus_tcp_server.h"

#define MODBUS_TCP_PREFIX_LENGTH 7U // 6 个 MBAP 字节 + Unit ID。

// 保留旧 API，已有调用者无需同时改名。
void ModbusTcp_ResetStorage(void) { ModbusCore_ResetStorage(); }
void ModbusTcp_ClearCoil(uint16_t address) { ModbusCore_ClearCoil(address); }

uint16_t ModbusTcp_ProcessRequest(const modbus_octet_t *request,
                                  uint16_t request_length,
                                  uint32_t detection_count,
                                  modbus_octet_t *response,
                                  uint16_t response_capacity,
                                  modbus_tcp_result_t *result)
{
    uint16_t mbap_length;
    uint16_t pdu_length;

    ModbusCore_ClearResult(result);
    if ((request == 0) || (response == 0) ||
        (request_length < 8U) || (response_capacity < 9U))
    {
        return 0U;
    }
    if ((request[2] != 0U) || (request[3] != 0U))
    {
        return 0U;
    }
    mbap_length = (uint16_t)(((uint32_t)request[4] << 8U) | request[5]);
    if ((mbap_length < 2U) || (mbap_length > MODBUS_MAX_PDU_LENGTH + 1U) ||
        ((uint32_t)mbap_length + 6U > request_length))
    {
        return 0U;
    }

    pdu_length = ModbusCore_ProcessPdu(
        request + MODBUS_TCP_PREFIX_LENGTH, (uint16_t)(mbap_length - 1U),
        detection_count, response + MODBUS_TCP_PREFIX_LENGTH,
        (uint16_t)(response_capacity - MODBUS_TCP_PREFIX_LENGTH), result);
    if (pdu_length == 0U)
    {
        return 0U;
    }

    response[0] = request[0];
    response[1] = request[1];
    response[2] = 0U;
    response[3] = 0U;
    response[4] = (modbus_octet_t)((pdu_length + 1U) >> 8U);
    response[5] = (modbus_octet_t)((pdu_length + 1U) & 0xFFU);
    response[6] = request[6];
    return (uint16_t)(MODBUS_TCP_PREFIX_LENGTH + pdu_length);
}
