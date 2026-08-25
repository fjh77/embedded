#include "key.h"
#include "main.h"
#include "oled.h"
#include "sensor.h"
#include "alarm.h"

volatile uint8_t g_oled_page = KEY_PAGE_SENSOR;  /* 当前页面(可被其他模块读) */
static uint8_t key1_last = 1;                    /* 上拉,未按下=1 */
static uint8_t key2_last = 1;

/* ===== 按页面重绘标题(清屏 + 静态文字) ===== */
static void oled_draw_title(uint8_t page)
{
    OLED_Clear();
    if (page == KEY_PAGE_SENSOR)
    {
        OLED_ShowString(0, 0, (uint8_t *)"TEMP:", 16);
        OLED_ShowString(0, 2, (uint8_t *)"LIGHT:", 16);
        OLED_ShowString(0, 4, (uint8_t *)"HUMI:", 16);
    }
    else
    {
        OLED_ShowString(0, 0, (uint8_t *)"ALARM:", 16);
        OLED_ShowString(0, 2, (uint8_t *)"TMP:", 16);
        OLED_ShowString(0, 4, (uint8_t *)"HUM:", 16);
        OLED_ShowString(0, 6, (uint8_t *)"LGT:", 16);
    }
}

/* ===== 按页面刷新数字(不清屏,只写数字区域) ===== */
static void oled_refresh(uint8_t page)
{
    if (page == KEY_PAGE_SENSOR)
    {
        /* 温度 xx.x C */
        OLED_ShowNum(64, 0, (unsigned int)(g_temp / 10), 2, 16);
        OLED_ShowChar(80, 0, '.', 16);
        OLED_ShowNum(88, 0, (unsigned int)(g_temp % 10), 1, 16);
        OLED_ShowChar(96, 0, 'C', 16);
        /* 光强 xxxx lux */
        OLED_ShowNum(64, 2, (unsigned int)g_light_lux, 4, 16);
        OLED_ShowString(104, 2, (uint8_t *)"lux", 16);
        /* 湿度 xxx % */
        OLED_ShowNum(64, 4, (unsigned int)g_humi, 3, 16);
        OLED_ShowChar(96, 4, '%', 16);
    }
    else
    {
        /* 报警次数 */
        OLED_ShowNum(64, 2, (unsigned int)g_alarm_cnt_temp,  3, 16);
        OLED_ShowNum(64, 4, (unsigned int)g_alarm_cnt_humi,  3, 16);
        OLED_ShowNum(64, 6, (unsigned int)g_alarm_cnt_light, 3, 16);
    }
}

void key_init(void)
{
    OLED_Init();
    OLED_Clear();
    oled_draw_title(KEY_PAGE_SENSOR);   /* 默认显示传感器状态页 */
 }

void key_scan(void)
{
    static uint8_t refresh_cnt = 0;
    uint8_t now = HAL_GPIO_ReadPin(KET1_GPIO_Port, KET1_Pin);

    /* 按键检测(每次调用都执行,不降频) */
    if (key1_last == 1 && now == 0)
    {
        HAL_Delay(20);
        if (HAL_GPIO_ReadPin(KET1_GPIO_Port, KET1_Pin) == 0)
        {
            g_oled_page = 1 - g_oled_page;
            oled_draw_title(g_oled_page);       /* 切页重绘(已批量,快) */
        }
    }
        key1_last = now;

    /* KEY2:按下清除报警状态(计数保留,回正常后重新报警) */
    uint8_t k2 = HAL_GPIO_ReadPin(KEY2_GPIO_Port, KEY2_Pin);
    if (key2_last == 1 && k2 == 0)
    {
        HAL_Delay(20);
        if (HAL_GPIO_ReadPin(KEY2_GPIO_Port, KEY2_Pin) == 0)
        {
            alarm_reset();
        }
    }
    key2_last = k2;

    /* 数字刷新:每 5 次调用(≈1s)刷一次,降低 I2C 负载 */
    if (++refresh_cnt >= 5)
    {
        refresh_cnt = 0;
        oled_refresh(g_oled_page);
    }
}
