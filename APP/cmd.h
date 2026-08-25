#ifndef __CMD_H
#define __CMD_H

#include "stm32f1xx_hal.h"
#include <stdint.h>

/**
 * @brief  解析LoRa收到的指令并执行对应动作
 * @param  data: 收到的数据指针
 * @param  len:  收到的数据长度
 * @retval 0=成功执行, -1=未知指令
 */
 
int app_cmd_process(uint8_t *data, uint16_t len);



#endif
