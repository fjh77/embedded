#ifndef __ALARM_H
#define __ALARM_H
#include <stdint.h>

extern volatile uint32_t g_alarm_cnt_temp;   /* 温度报警次数 */
extern volatile uint32_t g_alarm_cnt_humi;   /* 湿度报警次数 */
extern volatile uint32_t g_alarm_cnt_light;  /* 光照报警次数 */


extern volatile uint8_t g_alarm_now_temp;   /* 1=温度报警中 */
extern volatile uint8_t g_alarm_now_humi;   /* 1=湿度报警中 */
extern volatile uint8_t g_alarm_now_light;  /* 1=光照报警中 */


void alarm_check(void);
void alarm_reset(void);   /* KEY2 按下:关闭输出 + 撤防(计数保留,回正常后重新报警) */

#endif
