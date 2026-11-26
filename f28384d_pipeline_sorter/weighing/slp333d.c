#include "slp333d.h"

#include <float.h>
#include <string.h>
#include "driverlib.h"
#include "device.h"
#include "slp333d_config.h"

#if FLT_RADIX != 2 || FLT_MANT_DIG != 24 || FLT_MAX_EXP != 128
#error SLP333D_watch_candidate_requires_binary32_float
#endif
typedef char slp333d_float_size_check[sizeof(float) == sizeof(uint32_t) ? 1 : -1];

typedef enum
{
    WAIT_POLL,
    WAIT_TX,
    WAIT_REPLY
} phase_t;

volatile slp333d_watch_t g_weight_watch;
static phase_t phase;
static uint32_t phase_ms, last_byte_ms;
static uint16_t rx[SLP333D_RESPONSE_SIZE], rx_length, rx_extra;

static uint16_t crc16(const uint16_t *data, uint16_t length)
{
    uint16_t crc = 0xFFFFU;
    uint16_t i, bit;

    for (i = 0U; i < length; ++i)
    {
        crc ^= data[i];
        for (bit = 0U; bit < 8U; ++bit)
        {
            crc = (uint16_t)((crc >> 1U) ^ ((crc & 1U) ? 0xA001U : 0U));
        }
    }
    return crc;
}

static void start_query(uint32_t now_ms)
{
    uint16_t request[8] = {SLP333D_NODE_ID, 0x03U,
                            SLP333D_NET_WEIGHT_REGISTER >> 8U,
                            SLP333D_NET_WEIGHT_REGISTER & 0xFFU, 0U, 2U};
    uint16_t crc = crc16(request, 6U);
    uint16_t i;

    request[6] = crc & 0xFFU;
    request[7] = crc >> 8U;
    rx_length = 0U;
    rx_extra = 0U;
    SCI_resetRxFIFO(SLP333D_SCI_BASE);
    GPIO_writePin(SLP333D_DE_PIN, SLP333D_TX_LEVEL);
    /* 8 字节一次放入 16 字节空 FIFO，主循环不等待线上发送。 */
    for (i = 0U; i < 8U; ++i)
    {
        SCI_writeCharBlockingFIFO(SLP333D_SCI_BASE, request[i]);
    }
    phase = WAIT_TX;
    phase_ms = now_ms;
}

static void finish_query(uint32_t now_ms)
{
    uint16_t i;

    g_weight_watch.valid = 0U;
    g_weight_watch.exception_code = 0U;
    for (i = 0U; i < SLP333D_RESPONSE_SIZE; ++i)
    {
        g_weight_watch.rx_data[i] = i < rx_length ? rx[i] : 0U;
    }
    g_weight_watch.rx_length = rx_length;
    phase = WAIT_POLL;
    phase_ms = now_ms;
}

static void process_reply(uint32_t now_ms)
{
    uint16_t crc;
    uint32_t raw;
    float candidate;

    finish_query(now_ms);
    if (rx_extra || (rx_length != 9U && rx_length != 5U) ||
        rx[0] != SLP333D_NODE_ID)
    {
        ++g_weight_watch.frame_error_count;
        return;
    }

    crc = (uint16_t)(rx[rx_length - 2U] | (rx[rx_length - 1U] << 8U));
    if (crc != crc16(rx, (uint16_t)(rx_length - 2U)))
    {
        ++g_weight_watch.crc_error_count;
        return;
    }
    if (rx_length == 5U && rx[1] == 0x83U)
    {
        g_weight_watch.exception_code = rx[2];
        ++g_weight_watch.exception_count;
        return;
    }
    if (rx_length != 9U || rx[1] != 0x03U || rx[2] != 4U)
    {
        ++g_weight_watch.frame_error_count;
        return;
    }

    raw = ((uint32_t)rx[3] << 24U) | ((uint32_t)rx[4] << 16U) |
          ((uint32_t)rx[5] << 8U) | (uint32_t)rx[6];
    memcpy(&candidate, &raw, sizeof(candidate));
    g_weight_watch.raw = raw;
    g_weight_watch.float_candidate = candidate;
    ++g_weight_watch.ok_count;
    g_weight_watch.valid = 1U;
}

void slp333d_init(uint32_t now_ms)
{
    static const slp333d_watch_t initial = {0};

    GPIO_setPinConfig(SLP333D_TX_MUX);
    GPIO_setPinConfig(SLP333D_RX_MUX);
    GPIO_setPinConfig(SLP333D_DE_MUX);
    GPIO_setPadConfig(SLP333D_TX_PIN, GPIO_PIN_TYPE_STD);
    GPIO_setPadConfig(SLP333D_RX_PIN, GPIO_PIN_TYPE_STD);
    GPIO_setQualificationMode(SLP333D_RX_PIN, GPIO_QUAL_ASYNC);
    GPIO_writePin(SLP333D_DE_PIN, SLP333D_RX_LEVEL);
    GPIO_setPadConfig(SLP333D_DE_PIN, GPIO_PIN_TYPE_STD);
    GPIO_setDirectionMode(SLP333D_DE_PIN, GPIO_DIR_MODE_OUT);

    SCI_setConfig(SLP333D_SCI_BASE, DEVICE_LSPCLK_FREQ, SLP333D_BAUD_RATE,
                  SCI_CONFIG_WLEN_8 | SCI_CONFIG_STOP_ONE | SCI_CONFIG_PAR_NONE);
    SCI_enableFIFO(SLP333D_SCI_BASE);
    SCI_resetChannels(SLP333D_SCI_BASE);
    SCI_resetRxFIFO(SLP333D_SCI_BASE);
    SCI_resetTxFIFO(SLP333D_SCI_BASE);
    SCI_enableModule(SLP333D_SCI_BASE);

    g_weight_watch = initial;
    phase = WAIT_POLL;
    phase_ms = now_ms;
}

void slp333d_poll(uint32_t now_ms)
{
    uint16_t i, byte;
    uint32_t elapsed_ms = now_ms - phase_ms;

    if (phase == WAIT_POLL)
    {
        if (elapsed_ms >= SLP333D_POLL_MS)
        {
            start_query(now_ms);
        }
        return;
    }
    if (phase == WAIT_TX)
    {
        /* FIFO 空不等于停止位已发出，还要检查移位寄存器。 */
        if (!SCI_isTransmitterBusy(SLP333D_SCI_BASE) &&
            (HWREGH(SLP333D_SCI_BASE + SCI_O_CTL2) & SCI_CTL2_TXEMPTY) != 0U)
        {
            GPIO_writePin(SLP333D_DE_PIN, SLP333D_RX_LEVEL);
            phase = WAIT_REPLY;
            phase_ms = now_ms;
        }
        else if (elapsed_ms >= SLP333D_TX_TIMEOUT_MS)
        {
            GPIO_writePin(SLP333D_DE_PIN, SLP333D_RX_LEVEL);
            SCI_performSoftwareReset(SLP333D_SCI_BASE);
            SCI_resetTxFIFO(SLP333D_SCI_BASE);
            finish_query(now_ms);
            ++g_weight_watch.tx_timeout_count;
        }
        return;
    }

    if ((SCI_getRxStatus(SLP333D_SCI_BASE) & SCI_RXSTATUS_ERROR) != 0U ||
        SCI_getOverflowStatus(SLP333D_SCI_BASE))
    {
        SCI_performSoftwareReset(SLP333D_SCI_BASE);
        SCI_clearOverflowStatus(SLP333D_SCI_BASE);
        SCI_resetRxFIFO(SLP333D_SCI_BASE);
        finish_query(now_ms);
        ++g_weight_watch.uart_error_count;
        return;
    }

    for (i = 0U; i < 16U && SCI_getRxFIFOStatus(SLP333D_SCI_BASE) != SCI_FIFO_RX0; ++i)
    {
        byte = SCI_readCharNonBlocking(SLP333D_SCI_BASE) & 0xFFU;
        if (rx_length < SLP333D_RESPONSE_SIZE)
        {
            rx[rx_length++] = byte;
        }
        else
        {
            rx_extra = 1U;
        }
        last_byte_ms = now_ms;
    }

    if (rx_length != 0U && now_ms - last_byte_ms >= SLP333D_FRAME_IDLE_MS)
    {
        process_reply(now_ms);
    }
    else if (elapsed_ms >= SLP333D_REPLY_TIMEOUT_MS)
    {
        finish_query(now_ms);
        ++g_weight_watch.timeout_count;
    }
}
