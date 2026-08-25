#ifndef __LR22_LORA_H
#define __LR22_LORA_H

#include "stm32f1xx_hal.h"
#include <stdint.h>
#include <string.h>

#define LR22_LORA_UART          &huart3  //lora所用的串口
#define LR22_RX_BUF_SIZE        256   //缓冲区的最大字节

/* ===== 接收环形队列(4 帧缓存,消除覆盖错位) ===== */
#define LR22_RX_QUEUE_DEPTH   4

typedef struct {
    volatile uint8_t  data[LR22_RX_BUF_SIZE];
    volatile uint16_t len;
} lr22_rx_frame_t;

extern lr22_rx_frame_t g_rx_q[LR22_RX_QUEUE_DEPTH];
extern volatile uint8_t g_rx_q_count;     /* 队列中待处理帧数(中断+1,任务-1) */


void lr22_lora_init(void);
void lr22_lora_rx_irq(void);
int lr22_lora_send(uint8_t *data, uint16_t len);


#endif
