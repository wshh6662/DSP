#ifdef PHOTOELECTRIC_HOST_TEST
#include <driverlib.h>
#include <device.h>
#include <board.h>
#include <wizchip_conf.h>
#include <w5500.h>
#else
#include "driverlib.h"
#include "device.h"
#include "board.h"
#include "wizchip_conf.h"
#include "w5500.h"
#endif
#include "w5500_port.h"
#include "app_config.h"

// W5500 SPI 片选低有效，由 WIZnet 驱动在访问芯片时调用。
static void photoelectric_w5500_select(void)
{
    GPIO_writePin(W5500_CS, 0U);
}

// 一次芯片访问结束后释放片选。
static void photoelectric_w5500_deselect(void)
{
    GPIO_writePin(W5500_CS, 1U);
}

// C2000 的 8 位 SPI 数据需放在发送寄存器高 8 位；同时读取返回字节。
static uint8_t photoelectric_w5500_spi_transfer(uint8_t data)
{
    SPI_writeDataBlockingNonFIFO(mySPI0_BASE, (uint16_t)data << 8U);
    return (uint8_t)SPI_readDataBlockingNonFIFO(mySPI0_BASE);
}

// 发送填充字节产生 SPI 时钟，取回一个字节。
static uint8_t photoelectric_w5500_spi_read(void)
{
    return photoelectric_w5500_spi_transfer(0xFFU);
}

// SPI 写回调只需要发送数据，接收值在此丢弃。
static void photoelectric_w5500_spi_write(uint8_t data)
{
    (void)photoelectric_w5500_spi_transfer(data);
}

// 将 WIZnet 的连续读请求转换为逐字节 SPI 传输。
static void photoelectric_w5500_spi_read_burst(uint8_t *buffer,
                                                uint16_t length)
{
    uint16_t index;

    for (index = 0U; index < length; index++)
    {
        buffer[index] = photoelectric_w5500_spi_read();
    }
}

// 将 WIZnet 的连续写请求转换为逐字节 SPI 传输。
static void photoelectric_w5500_spi_write_burst(uint8_t *buffer,
                                                 uint16_t length)
{
    uint16_t index;

    for (index = 0U; index < length; index++)
    {
        photoelectric_w5500_spi_write(buffer[index]);
    }
}

// 硬件复位、注册 SPI 回调、分配 Socket 缓冲区并写入静态网络参数。
int32_t w5500_port_init(uint16_t socket_index, volatile uint16_t *version)
{
    // 两行分别配置 TX/RX 容量，各16KB分配给当前配置的socket。
    uint8_t socket_buffer[2][8] = {{0U}, {0U}};
    wiz_NetInfo network = {
        .mac = APP_TCP_MAC,
        .ip = APP_TCP_IP,
        .sn = APP_TCP_MASK,
        .gw = APP_TCP_GATEWAY
    };

    if ((socket_index >= 8U) || (version == 0))
    {
        return -1;
    }

    socket_buffer[0][socket_index] = 16U;
    socket_buffer[1][socket_index] = 16U;

    // 拉低复位后等待芯片启动，再访问寄存器。
    GPIO_writePin(W5500_RST, 0U);
    DEVICE_DELAY_US(100000U);
    GPIO_writePin(W5500_RST, 1U);
    DEVICE_DELAY_US(500000U);

    // 库通过这些回调操作实际的 GPIO 和 SPI 外设。
    reg_wizchip_cs_cbfunc(photoelectric_w5500_select,
                          photoelectric_w5500_deselect);
    reg_wizchip_spi_cbfunc(photoelectric_w5500_spi_read,
                           photoelectric_w5500_spi_write);
    reg_wizchip_spiburst_cbfunc(photoelectric_w5500_spi_read_burst,
                                photoelectric_w5500_spi_write_burst);

    if (ctlwizchip(CW_INIT_WIZCHIP, socket_buffer) != 0)
    {
        return -1;
    }

    // 版本寄存器不是 0x04 时，SPI 通信或芯片状态不符合 W5500 预期。
    *version = getVERSIONR();
    if (*version != 0x04U)
    {
        return -2;
    }

    return ctlnetwork(CN_SET_NETINFO, &network);
}
