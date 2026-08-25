#include "lr22_lora.h"
#include "dma.h"
#include "usart.h"
#include "cmsis_os.h"
extern osSemaphoreId_t lora_rx_semHandle;   /* freertos.c 中由 CubeMX 生成 */
extern osMutexId_t lora_tx_mutexHandle;   /* freertos.c 中由 CubeMX 生成 */


/* ===== 接收环形队列 ===== */
lr22_rx_frame_t g_rx_q[LR22_RX_QUEUE_DEPTH];//取数据
volatile uint8_t g_rx_q_count = 0;//存数据
static uint8_t  g_rx_write_idx = 0;   /* DMA 当前写入哪一帧(仅中断改) */

void lr22_lora_init(void)
{
    HAL_Delay(100);                       // 等模块上电稳定
    __HAL_UART_ENABLE_IT(LR22_LORA_UART, UART_IT_IDLE);           // 空闲中断
    HAL_UART_Receive_DMA(LR22_LORA_UART, (uint8_t *)g_rx_q[0].data,
                         LR22_RX_BUF_SIZE);                       // 初始写第 0 帧
}


//空闲中断处理:DMA 直接写入队列帧,中断只换帧不拷贝
void lr22_lora_rx_irq(void)
{
    if (__HAL_UART_GET_FLAG(&huart3, UART_FLAG_IDLE) != RESET)
    {
        __HAL_UART_CLEAR_IDLEFLAG(&huart3);
        HAL_UART_DMAStop(&huart3);   // 稳定当前帧
        g_rx_q[g_rx_write_idx].len = LR22_RX_BUF_SIZE - __HAL_DMA_GET_COUNTER(&hdma_usart3_rx);

        if (g_rx_q_count < LR22_RX_QUEUE_DEPTH && g_rx_q[g_rx_write_idx].len > 0)
        {
            g_rx_q_count++;                                  // 登记一帧待处理
            g_rx_write_idx = (g_rx_write_idx + 1) % LR22_RX_QUEUE_DEPTH;
            if (lora_rx_semHandle != NULL) osSemaphoreRelease(lora_rx_semHandle);
        }
        /* 队列满:丢弃本帧,write_idx 不动,下一帧覆盖本帧 */

        /* 准备接收下一帧(写新帧;队列满则覆盖刚才丢弃的帧) */
        HAL_UART_Receive_DMA(LR22_LORA_UART,
                             (uint8_t *)g_rx_q[g_rx_write_idx].data,
                             LR22_RX_BUF_SIZE);
    }
}

//发送函数(AUX 忙检测 + 互斥,解决半双工撞车)
//AUX 语义:高=发送中/接收中,低=空闲
int lr22_lora_send(uint8_t *data, uint16_t len)
{
    uint32_t t0;

    if (data == NULL || len == 0) return -1;

    /* 1) 发送互斥:同一时刻只允许一个发送者 */
    if (osMutexAcquire(lora_tx_mutexHandle, 1000) != osOK)
        return -1;

    /* 2) 等模块空闲(AUX=低),超时 500ms 兜底 */
    t0 = HAL_GetTick();
    while (HAL_GPIO_ReadPin(LORA_AUX_GPIO_Port, LORA_AUX_Pin) != GPIO_PIN_RESET)
    {
        if (HAL_GetTick() - t0 > 500)
        {
            osMutexRelease(lora_tx_mutexHandle);
            return -1;
        }
    }

    /* 3) 串口下发整帧(9600bps,一帧约 25ms) */
    if (HAL_UART_Transmit(&huart3, data, len, 500) != HAL_OK)
    {
        osMutexRelease(lora_tx_mutexHandle);
        return -1;
    }

    /* 4) 等 AUX 变高(模块开始空中发射),超时 1s 兜底
           (若发射太快没看到上升沿,直接进入第 5 步也不影响) */
    t0 = HAL_GetTick();
    while (HAL_GPIO_ReadPin(LORA_AUX_GPIO_Port, LORA_AUX_Pin) == GPIO_PIN_RESET)
    {
        if (HAL_GetTick() - t0 > 1000) break;
    }

    /* 5) 等 AUX 回到低(空中发射完成),超时 2s 兜底 */
    t0 = HAL_GetTick();
    while (HAL_GPIO_ReadPin(LORA_AUX_GPIO_Port, LORA_AUX_Pin) != GPIO_PIN_RESET)
    {
        if (HAL_GetTick() - t0 > 2000) break;
    }

    osMutexRelease(lora_tx_mutexHandle);
    return len;
}





