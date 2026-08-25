#include "cmd.h"
#include "main.h"
#include "lr22_lora.h"
#include <string.h>
#include "sensor.h"
#include <stdio.h>
#include "alarm.h" 
// ========== 工具宏：匹配字符串指令 ==========
/* ====1.比字符串长度
		===2.比是否每个字节相同
		*/
#define CMD_MATCH(buf, len, str)  \
    ((len) == sizeof(str) - 1 && memcmp((buf), (str), sizeof(str) - 1) == 0)
//buf是收到的data数据，与app_cmd_process里的解析指令进行校对是否一致
		
int app_cmd_process(uint8_t *data, uint16_t len)
{
    if (data == NULL || len == 0) return -1;

	
	 // ======== 传感器上报 ========
      if (CMD_MATCH(data, len, "GET_SENSOR"))
    {
        char buf[80];
        int t = g_temp;
        int n = snprintf(buf, sizeof(buf),
            "LIGHT:%lu,HUMI:%u,TEMP:%d.%d,TA:%u,HA:%u,LA:%u,TC:%lu,HC:%lu,LC:%lu\r\n",
            (unsigned long)g_light_lux, g_humi,
            t / 10, (t < 0 ? -t : t) % 10,
            (unsigned int)g_alarm_now_temp, (unsigned int)g_alarm_now_humi,
            (unsigned int)g_alarm_now_light,
            g_alarm_cnt_temp, g_alarm_cnt_humi, g_alarm_cnt_light);
        lr22_lora_send((uint8_t *)buf, (uint16_t)n);
        return 0;
    }
		
    // ======== 蜂鸣器控制 ========
    if (CMD_MATCH(data, len, "BUZZER_ON"))
    {
        HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
        lr22_lora_send((uint8_t *)"OK:BUZZER_ON\r\n", 14);
        return 0;
    }
    if (CMD_MATCH(data, len, "BUZZER_OFF"))
    {
        HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
        lr22_lora_send((uint8_t *)"OK:BUZZER_OFF\r\n", 15);
        return 0;
    }

    // ======== LED控制 ========
    if (CMD_MATCH(data, len, "LED1_ON"))
    {
        HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_SET);
        lr22_lora_send((uint8_t *)"OK:LED1_ON\r\n", 12);
        return 0;
    }
    if (CMD_MATCH(data, len, "LED1_OFF"))
    {
        HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_RESET);
        lr22_lora_send((uint8_t *)"OK:LED1_OFF\r\n", 13);
        return 0;
    }
    if (CMD_MATCH(data, len, "LED2_ON"))
    {
        HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, GPIO_PIN_SET);
        lr22_lora_send((uint8_t *)"OK:LED2_ON\r\n", 12);
        return 0;
    }
    if (CMD_MATCH(data, len, "LED2_OFF"))
    {
        HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, GPIO_PIN_RESET);
        lr22_lora_send((uint8_t *)"OK:LED2_OFF\r\n", 13);
        return 0;
    }
    if (CMD_MATCH(data, len, "LED3_ON"))
    {
        HAL_GPIO_WritePin(LED3_GPIO_Port, LED3_Pin, GPIO_PIN_SET);
        lr22_lora_send((uint8_t *)"OK:LED3_ON\r\n", 12);
        return 0;
    }
    if (CMD_MATCH(data, len, "LED3_OFF"))
    {
        HAL_GPIO_WritePin(LED3_GPIO_Port, LED3_Pin, GPIO_PIN_RESET);
        lr22_lora_send((uint8_t *)"OK:LED3_OFF\r\n", 13);
        return 0;
    }

    // ======== 未知指令 ========
    lr22_lora_send((uint8_t *)"ERR:UNKNOWN\r\n", 13);
    return -1;
}
