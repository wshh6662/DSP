#include "modbus_rtu_server.h"

// CRC16/Modbus：初值 0xFFFF，逐位右移，使用反向多项式 0xA001。
uint16_t ModbusRtu_CalculateCrc(const modbus_octet_t *data,
                                uint16_t length)
{
    uint16_t crc = 0xFFFFU;
    uint16_t index;
    uint16_t bit;

    for (index = 0U; index < length; index++)
    {
        crc ^= (uint16_t)data[index];

        for (bit = 0U; bit < 8U; bit++)
        {
            if ((crc & 1U) != 0U)
            {
                crc = (uint16_t)((crc >> 1U) ^ 0xA001U);
            }
            else
            {
                crc >>= 1U;
            }
        }
    }

    return crc;
}

// RTU 只处理站号和 CRC，功能码/存储由共用 PDU 核心处理。
uint16_t ModbusRtu_ProcessRequest(const modbus_octet_t *request,
                                  uint16_t request_length,
                                  uint16_t slave_address,
                                  uint32_t detection_count,
                                  modbus_octet_t *response,
                                  uint16_t response_capacity,
                                  modbus_tcp_result_t *result)
{
    uint16_t request_address;
    uint16_t received_crc;
    uint16_t pdu_length;
    uint16_t response_length;
    uint16_t crc;
    // 广播或调用者响应空间不足时仍执行合法写操作，保持原有语义。
    // 写应答最多 5 个 PDU octet；不再构造两份 260 元素的 TCP ADU。
    modbus_octet_t write_reply[5];
    modbus_octet_t *pdu_response;
    uint16_t pdu_capacity;

    ModbusCore_ClearResult(result);
    if ((request == 0) || (response == 0) ||
        (request_length < 4U) || (request_length > MODBUS_RTU_MAX_ADU_LENGTH) ||
        (slave_address == 0U) || (slave_address > 247U))
    {
        return 0U;
    }
    request_address = (uint16_t)request[0];
    if ((request_address != 0U) && (request_address != slave_address))
    {
        return 0U;
    }
    received_crc = (uint16_t)((uint32_t)request[request_length - 2U] |
                             ((uint32_t)request[request_length - 1U] << 8U));
    if (received_crc != ModbusRtu_CalculateCrc(request, (uint16_t)(request_length - 2U)))
    {
        return 0U;
    }

    if ((request_address == 0U) || (response_capacity < 8U))
    {
        pdu_response = write_reply;
        pdu_capacity = 5U;
    }
    else
    {
        pdu_response = response + 1U;
        pdu_capacity = (uint16_t)(response_capacity - 3U);
    }
    pdu_length = ModbusCore_ProcessPdu(
        request + 1U, (uint16_t)(request_length - 3U), detection_count,
        pdu_response, pdu_capacity, result);
    if ((request_address == 0U) || (pdu_length == 0U))
    {
        return 0U;
    }
    response_length = (uint16_t)(pdu_length + 3U);
    if ((response_length > response_capacity) ||
        (response_length > MODBUS_RTU_MAX_ADU_LENGTH))
    {
        return 0U;
    }
    if (pdu_response == write_reply)
    {
        uint16_t index;
        for (index = 0U; index < pdu_length; index++)
        {
            response[index + 1U] = write_reply[index];
        }
    }
    response[0] = (modbus_octet_t)request_address;
    crc = ModbusRtu_CalculateCrc(response, (uint16_t)(response_length - 2U));
    response[response_length - 2U] = (modbus_octet_t)(crc & 0xFFU);
    response[response_length - 1U] = (modbus_octet_t)(crc >> 8U);
    return response_length;
}
