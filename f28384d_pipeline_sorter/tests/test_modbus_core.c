#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "modbus_core.h"
#include "modbus_rtu_server.h"

static void expect_pdu(const modbus_octet_t *request, uint16_t length,
                       const modbus_octet_t *expected, uint16_t expected_length)
{
    modbus_octet_t response[253];
    modbus_result_t result;
    uint16_t n = ModbusCore_ProcessPdu(request, length, 0x12345678UL,
                                      response, 253U, &result);
    assert(n == expected_length);
    assert(memcmp(response, expected, n * sizeof(response[0])) == 0);
}

int main(void)
{
    const modbus_octet_t write_reg[] = {6, 0, 10, 0xAB, 0xCD};
    const modbus_octet_t read_reg[] = {3, 0, 10, 0, 1};
    const modbus_octet_t read_reply[] = {3, 2, 0xAB, 0xCD};
    const modbus_octet_t count_req[] = {3, 0, 4, 0, 2};
    const modbus_octet_t count_reply[] = {3, 4, 0x56, 0x78, 0x12, 0x34};
    const modbus_octet_t write_coil[] = {5, 0, 82, 0xFF, 0};
    const modbus_octet_t read_coil[] = {1, 0, 82, 0, 1};
    const modbus_octet_t coil_on[] = {1, 1, 1};
    const modbus_octet_t coil_off[] = {1, 1, 0};
    const modbus_octet_t invalid[] = {0x7F};
    const modbus_octet_t invalid_reply[] = {0xFF, 1};
    const modbus_octet_t short_write[] = {6};
    const modbus_octet_t short_reply[] = {0x86, 3};
    modbus_octet_t frame[8] = {0, 6, 0, 10, 0xAB, 0xCD, 0, 0};
    modbus_octet_t response[8];
    modbus_result_t result;
    uint16_t crc;

    ModbusCore_ResetStorage();
    expect_pdu(write_reg, 5, write_reg, 5);
    expect_pdu(read_reg, 5, read_reply, 4);
    expect_pdu(count_req, 5, count_reply, 6);
    expect_pdu(write_coil, 5, write_coil, 5);
    expect_pdu(read_coil, 5, coil_on, 3);
    ModbusCore_ClearCoil(82);
    expect_pdu(read_coil, 5, coil_off, 3);
    expect_pdu(invalid, 1, invalid_reply, 2);
    expect_pdu(short_write, 1, short_reply, 2);
    assert(ModbusCore_ProcessPdu(0, 0, 0, response, 8, &result) == 0);
    assert(result.function == 0 && result.write_quantity == 0);

    // RTU links with core alone, broadcasts execute but never reply.
    ModbusCore_ResetStorage();
    crc = ModbusRtu_CalculateCrc(frame, 6);
    frame[6] = crc & 0xFFU; frame[7] = crc >> 8;
    assert(ModbusRtu_ProcessRequest(frame, 8, 1, 0, response, 0, &result) == 0);
    assert(result.function == 6 && result.write_quantity == 1);
    expect_pdu(read_reg, 5, read_reply, 4);

    // Unicast write retains the legacy side effect even with no reply space.
    ModbusCore_ResetStorage();
    frame[0] = 1;
    crc = ModbusRtu_CalculateCrc(frame, 6);
    frame[6] = crc & 0xFFU; frame[7] = crc >> 8;
    assert(ModbusRtu_ProcessRequest(frame, 8, 1, 0, response, 0, &result) == 0);
    expect_pdu(read_reg, 5, read_reply, 4);
    assert(ModbusRtu_ProcessRequest(frame, 8, 1, 0, frame, 8, &result) == 8);
    assert(frame[0] == 1 && frame[1] == 6 && frame[4] == 0xAB && frame[5] == 0xCD);
    puts("Modbus shared PDU and RTU independence tests passed");
    return 0;
}
