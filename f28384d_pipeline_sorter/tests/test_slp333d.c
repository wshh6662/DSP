#include <assert.h>
#include <stddef.h>
#include "driverlib.h"
#include "weighing/slp333d.h"

static const uint16_t expected_request[] = {15,3,3,234,0,2,0xE4,0x95};
static const uint16_t reply[] = {15,3,4,0x3F,0xC0,0,0,0x19,0xDB};
static const uint16_t exception[] = {15,0x83,2,0xA1,0x32};
static const uint16_t wrong_slave[] = {16,3,4,0x3F,0xC0,0,0,0xF7,0x1A};
static uint16_t input[12], input_length, input_offset, tx_length, rx_status;
static uint32_t direction;
static bool fifo_busy;
static volatile uint16_t ctl2;

void GPIO_setPinConfig(uint32_t mux) { (void)mux; }
void GPIO_setPadConfig(uint32_t pin, uint32_t pad) { (void)pin; (void)pad; }
void GPIO_setQualificationMode(uint32_t pin, uint32_t qual) { (void)pin; (void)qual; }
void GPIO_setDirectionMode(uint32_t pin, uint32_t dir) { (void)pin; (void)dir; }
void GPIO_writePin(uint32_t pin, uint32_t value)
{
    assert(pin == 133U);
    direction = value;
}
void SCI_setConfig(uint32_t base, uint32_t clock, uint32_t baud, uint32_t config)
{
    assert(base == SCIB_BASE && clock != 0U && baud == 9600U);
    assert(config == (SCI_CONFIG_WLEN_8 | SCI_CONFIG_STOP_ONE | SCI_CONFIG_PAR_NONE));
}
void SCI_enableFIFO(uint32_t base) { (void)base; }
void SCI_resetChannels(uint32_t base) { (void)base; }
void SCI_resetRxFIFO(uint32_t base) { (void)base; input_length = input_offset = 0U; }
void SCI_resetTxFIFO(uint32_t base) { (void)base; }
void SCI_enableModule(uint32_t base) { (void)base; }
void SCI_performSoftwareReset(uint32_t base) { (void)base; rx_status = 0U; }
uint16_t SCI_getRxStatus(uint32_t base) { (void)base; return rx_status; }
bool SCI_getOverflowStatus(uint32_t base) { (void)base; return false; }
void SCI_clearOverflowStatus(uint32_t base) { (void)base; }
uint16_t SCI_getRxFIFOStatus(uint32_t base) { (void)base; return input_length-input_offset; }
uint16_t SCI_readCharNonBlocking(uint32_t base)
{
    assert(base == SCIB_BASE && direction == 0U && input_offset < input_length);
    return input[input_offset++];
}
void SCI_writeCharBlockingFIFO(uint32_t base, uint16_t byte)
{
    assert(base == SCIB_BASE && direction == 1U);
    assert(byte == expected_request[tx_length % 8U]);
    ++tx_length;
}
bool SCI_isTransmitterBusy(uint32_t base) { (void)base; return fifo_busy; }
volatile uint16_t *test_hwregh(uint32_t address)
{
    assert(address == SCIB_BASE + SCI_O_CTL2);
    return &ctl2;
}

static void feed(const uint16_t *frame, uint16_t length)
{
    uint16_t i;
    assert(length <= sizeof input / sizeof input[0]);
    for (i = 0; i < length; ++i) { input[i] = frame[i]; }
    input_length = length;
    input_offset = 0U;
}

static void query(uint32_t t)
{
    uint16_t before = tx_length;
    fifo_busy = true;
    ctl2 = 0U;
    slp333d_poll(t);
    assert(tx_length == before + 8U && direction == 1U);
    slp333d_poll(t + 8U);
    assert(direction == 1U);
    fifo_busy = false;
    slp333d_poll(t + 9U);
    assert(direction == 1U); /* FIFO empty but final character still shifting. */
    ctl2 = SCI_CTL2_TXEMPTY;
    slp333d_poll(t + 10U);
    assert(direction == 0U);
}

int main(void)
{
    slp333d_init(0U);
    slp333d_poll(499U);
    assert(tx_length == 0U && direction == 0U && !g_weight_watch.valid);
    query(500U);
    feed(reply, 4U);
    slp333d_poll(516U);
    assert(!g_weight_watch.valid);
    feed(&reply[4], 5U);
    slp333d_poll(521U);
    slp333d_poll(526U);
    assert(g_weight_watch.valid && g_weight_watch.ok_count == 1U);
    assert(g_weight_watch.rx_length == 9U && g_weight_watch.rx_data[8] == 0xDB);
    assert(g_weight_watch.raw == 0x3FC00000UL && g_weight_watch.float_candidate == 1.5f);

    query(1026U);
    feed(reply, 9U);
    input[8] ^= 1U;
    slp333d_poll(1046U);
    slp333d_poll(1051U);
    assert(!g_weight_watch.valid && g_weight_watch.crc_error_count == 1U);
    assert(g_weight_watch.raw == 0x3FC00000UL && g_weight_watch.ok_count == 1U);

    query(1551U);
    feed(exception, 5U);
    slp333d_poll(1569U);
    slp333d_poll(1574U);
    assert(!g_weight_watch.valid && g_weight_watch.exception_code == 2U);
    assert(g_weight_watch.exception_count == 1U);

    query(2074U);
    feed(wrong_slave, 9U);
    slp333d_poll(2094U);
    slp333d_poll(2099U);
    assert(!g_weight_watch.valid && g_weight_watch.frame_error_count == 1U);

    query(2599U);
    slp333d_poll(2809U);
    assert(!g_weight_watch.valid && g_weight_watch.timeout_count == 1U);
    assert(g_weight_watch.rx_length == 0U);

    query(3309U);
    rx_status = SCI_RXSTATUS_ERROR;
    slp333d_poll(3320U);
    assert(!g_weight_watch.valid && g_weight_watch.uart_error_count == 1U);

    slp333d_poll(3820U);
    fifo_busy = true;
    slp333d_poll(3870U);
    assert(direction == 0U && g_weight_watch.tx_timeout_count == 1U);

    slp333d_init(UINT32_MAX - 249U);
    query(250U); /* Polling period remains correct across tick wraparound. */
    feed(reply, 9U);
    slp333d_poll(270U);
    slp333d_poll(275U);
    assert(g_weight_watch.valid && g_weight_watch.ok_count == 1U);
    return 0;
}
