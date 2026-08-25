#include "alarm.h"
#include "main.h"
#include "sensor.h"

/* ========== 报警阈值(滞回,防临界抖动) ========== */
/* 温度:>35.0°C 蜂鸣器+LED2 开,<33.0°C 关 */
#define TEMP_ON_TH     350   /* g_temp×10:350 = 35.0°C */
#define TEMP_OFF_TH    330

/* 湿度:>45% LED3 开,<40% 关 */
#define HUMI_ON_TH     45
#define HUMI_OFF_TH    40

/* 光照:>1000 lux LED1 开,<800 lux 关 */
#define LIGHT_ON_TH    1000
#define LIGHT_OFF_TH   800

/* ========== 状态变量(记住当前是否在报警,只在翻转时操作 GPIO) ========== */
static uint8_t temp_alert  = 0;   /* 温度报警状态 */
static uint8_t humi_alert  = 0;   /* 湿度报警状态 */
static uint8_t light_alert = 0;   /* 光照报警状态 */



static uint8_t temp_armed  = 1;   /* 1=可报警,0=已报警待回正常(KEY2 撤防) */
static uint8_t humi_armed  = 1;
static uint8_t light_armed = 1;



volatile uint32_t g_alarm_cnt_temp  = 0;
volatile uint32_t g_alarm_cnt_humi  = 0;
volatile uint32_t g_alarm_cnt_light = 0;


volatile uint8_t g_alarm_now_temp  = 0;
volatile uint8_t g_alarm_now_humi  = 0;
volatile uint8_t g_alarm_now_light = 0;
void alarm_check(void)
{
    /* ---- 温度:蜂鸣器 + LED2 ---- */
    if (g_temp == 0x7FFF)          /* 无效读数(未接/转换失败)不动作 */
    {
        /* 保持现状,不误触发 */
    }
    else if (g_temp > TEMP_ON_TH)
    {
       if (temp_armed && !temp_alert)
        {
            HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
            HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, GPIO_PIN_SET);
					g_alarm_cnt_temp++;
            temp_alert = 1;
					temp_armed = 0; 
        }
    }
    else if (g_temp < TEMP_OFF_TH)
    {
			 temp_armed = 1; 
        if (temp_alert)
        {
            HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, GPIO_PIN_RESET);
            temp_alert = 0;
        }
    }

    /* ---- 湿度:LED3 ---- */
    if (g_humi > HUMI_ON_TH)
    {
        if (humi_armed && !humi_alert)
        {
            HAL_GPIO_WritePin(LED3_GPIO_Port, LED3_Pin, GPIO_PIN_SET);
					g_alarm_cnt_humi++; 
            humi_alert = 1;
					humi_armed = 0;
        }
    }
    else if (g_humi < HUMI_OFF_TH)
    {
					humi_armed = 1;
        if (humi_alert)
        {
            HAL_GPIO_WritePin(LED3_GPIO_Port, LED3_Pin, GPIO_PIN_RESET);
            humi_alert = 0;
        }
    }

    /* ---- 光照:LED1 ---- */
    if (g_light_lux > LIGHT_ON_TH)
    {
        if (light_armed && !light_alert)
        {
            HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_SET);
					g_alarm_cnt_light++; 
            light_alert = 1;
					light_armed = 0;
        }
    }
    else if (g_light_lux < LIGHT_OFF_TH)
    {
				 light_armed = 1;
        if (light_alert)
        {
            HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_RESET);
            light_alert = 0;
        }
    }
		 g_alarm_now_temp  = temp_alert;
    g_alarm_now_humi  = humi_alert;
    g_alarm_now_light = light_alert;
}


/* ===== KEY2:清除报警状态 + 撤防(计数保留,回到正常值后才重新报警) ===== */
void alarm_reset(void)
{
    /* 关闭所有报警输出 */
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LED3_GPIO_Port, LED3_Pin, GPIO_PIN_RESET);

    /* 撤防:即使当前在报警区也不报警,回正常值后重新武装 */
    temp_alert = 0;  temp_armed = 0;
    humi_alert = 0;  humi_armed = 0;
    light_alert = 0; light_armed = 0;
}
