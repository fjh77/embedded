#ifndef __DS18B20_H
#define __DS18B20_H
#include <stdint.h>

void     ds18b20_init(void);          /* 初始化 + 启动首次转换 */
void     ds18b20_start_conv(void);    /* 启动温度转换(立即返回) */
int16_t  ds18b20_read_result(void);   /* 读上次转换结果,×10;失败返回 0x7FFF */

#endif
