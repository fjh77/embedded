#ifndef __KEY_H
#define __KEY_H
#include <stdint.h>

#define KEY_PAGE_SENSOR   0   /* 页面0:传感器状态 */
#define KEY_PAGE_ALARM    1   /* 页面1:报警次数 */

void key_init(void);    /* OLED 初始化 + 默认页 */
void key_scan(void);    /* 按键检测 + 页面切换 + OLED 刷新(200ms 调用) */

#endif
