#ifndef __SENSOR_H
#define __SENSOR_H
#include <stdint.h>

void sensor_update(void);

extern volatile uint16_t g_light_adc;
extern volatile uint32_t g_light_lux;

extern volatile uint16_t g_humi_adc;   /* 新增:湿度 ADC 原始值 */
extern volatile uint16_t g_humi;       /* 新增:湿度 %RH(0~100) */


extern volatile int16_t g_temp;   /* 温度×10 */

#endif
