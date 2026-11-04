//#############################################################################
// FILE:   camera_result.c
// TITLE:  TCP 字节流中的相机判定结果解析
//#############################################################################

#include "camera_result.h"

volatile uint16_t g_camera_inspection_result = CAMERA_INSPECTION_NONE;
volatile uint32_t g_camera_inspection_result_count = 0U;
volatile uint32_t g_camera_inspection_bad_count = 0U;
volatile uint32_t g_camera_inspection_invalid_count = 0U;

// 0~3：匹配tcmc前缀；4：等待结果1/2；5：等待结束逗号。
static uint16_t camera_result_state = 0U;
static uint16_t camera_result_candidate = CAMERA_INSPECTION_NONE;

void camera_result_init(void)
{
    g_camera_inspection_result = CAMERA_INSPECTION_NONE;
    g_camera_inspection_result_count = 0U;
    g_camera_inspection_bad_count = 0U;
    g_camera_inspection_invalid_count = 0U;
    camera_result_state = 0U;
    camera_result_candidate = CAMERA_INSPECTION_NONE;
}

void camera_result_reset_partial_frame(void)
{
    // 断线只丢弃未收齐的报文，保留最近结果和累计事件，避免重连重复报警。
    camera_result_state = 0U;
    camera_result_candidate = CAMERA_INSPECTION_NONE;
}

void camera_result_feed_byte(camera_result_octet_t value)
{
    static const camera_result_octet_t prefix[4] = {'t', 'c', 'm', 'c'};

    if (camera_result_state < 4U)
    {
        if (value == prefix[camera_result_state])
        {
            camera_result_state++;
        }
        else
        {
            // 不匹配时，当前字节仍可能是下一条报文的起始t。
            if (value == (camera_result_octet_t)'t')
            {
                camera_result_state = 1U;
            }
            else
            {
                camera_result_state = 0U;
            }
        }
        return;
    }

    if (camera_result_state == 4U)
    {
        if (value == (camera_result_octet_t)'1')
        {
            camera_result_candidate = CAMERA_INSPECTION_GOOD;
            camera_result_state = 5U;
        }
        else if (value == (camera_result_octet_t)'2')
        {
            camera_result_candidate = CAMERA_INSPECTION_BAD;
            camera_result_state = 5U;
        }
        else
        {
            g_camera_inspection_invalid_count++;
            camera_result_reset_partial_frame();
        }
        return;
    }

    // 必须收到结束逗号才发布结果，半帧不能改变灯光或触发报警。
    if (value == (camera_result_octet_t)',')
    {
        g_camera_inspection_result = camera_result_candidate;
        g_camera_inspection_result_count++;
        if (camera_result_candidate == CAMERA_INSPECTION_BAD)
        {
            g_camera_inspection_bad_count++;
        }
    }
    camera_result_reset_partial_frame();
}
