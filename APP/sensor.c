#include "sensor.h"
#include "main.h"
#include "adc.h"
#include <math.h>
#include "ds18b20.h"


/* ===== GL5516 光敏电阻 lux 换算 =====
 * 公式:lux = L0 * [ (4095/ADC0 - 1) / (4095/ADC - 1) ]^(1/γ)
 * γ 为 GL5516 灵敏度指数(典型 0.75)
 * 只需一个校准点:把模块放在已知光照下,记录 (真实lux, 固件ADC)
 */
#define LIGHT_GAMMA        0.75f   /* GL5516 灵敏度指数 */
#define LIGHT_CAL_LUX      400.0f  /* 校准点:真实光照 lux(照度计/手机App测) */
#define LIGHT_CAL_ADC      2850.0f /* 校准点:该光照下固件 ADC 均值 */
#define LIGHT_MAX_LUX      5000.0f /* 输出上限(强光削顶钳位) */

volatile uint16_t g_light_adc = 0;
volatile uint32_t g_light_lux = 0;


/* ===== 土壤湿度换算(占位线性;干高湿低) =====
 * 干:探针电阻大 → AO 高(adc 大)→ %RH 小
 * 湿:探针电阻小 → AO 低(adc 小)→ %RH 大
 * 实测方向相反时,把 HUMI_DRY_ADC_HIGH 改成 0 即可
 */
#define HUMI_DRY_ADC_HIGH   1

volatile uint16_t g_humi_adc = 0;
volatile uint16_t g_humi = 0;
static uint16_t humi_smooth = 0;        /* 滤波后的湿度 */
static uint8_t  humi_smooth_valid = 0;  /* 首次读数标记 */

volatile int16_t g_temp = 0;
static uint8_t temp_warmup = 2;   /* 上电丢弃前 2 次转换结果(DS18B20 默认 85°C) */

static uint32_t adc_to_lux(uint16_t adc)
{
    float a, b, ratio, lux;

    if (adc >= 4070) return (uint32_t)LIGHT_MAX_LUX;  /* 接近满量程:削顶 */
    if (adc == 0) adc = 1;

    a = 4095.0f / LIGHT_CAL_ADC - 1.0f;
    b = 4095.0f / (float)adc - 1.0f;
    ratio = a / b;

    lux = LIGHT_CAL_LUX * powf(ratio, 1.0f / LIGHT_GAMMA);
    if (lux > LIGHT_MAX_LUX) lux = LIGHT_MAX_LUX;
    return (uint32_t)lux;
}

//void sensor_update(void)
//{
//    uint32_t sum = 0;
//    uint8_t i;
//    for (i = 0; i < 4; i++)
//    {
//        HAL_ADC_Start(&hadc1);
//        if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK)
//            sum += HAL_ADC_GetValue(&hadc1);
//        HAL_ADC_Stop(&hadc1);
//    }
//    g_light_adc = (uint16_t)(sum / 4);
//    g_light_lux = adc_to_lux(g_light_adc);
//}






void sensor_update(void)
{
    uint32_t sum = 0;
    ADC_ChannelConfTypeDef sConfig = {0};
    uint8_t i;

    /* ---- 光强 PA1 = ADC1_IN1 ---- */
    for (i = 0; i < 4; i++)
    {
        HAL_ADC_Start(&hadc1);
        if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK)
            sum += HAL_ADC_GetValue(&hadc1);
        HAL_ADC_Stop(&hadc1);
    }
    g_light_adc = (uint16_t)(sum / 4);
    g_light_lux = adc_to_lux(g_light_adc);

    /* ---- 湿度 PA2 = ADC1_IN2:切换通道读取 ---- */
    sConfig.Channel = ADC_CHANNEL_2;
    sConfig.Rank = ADC_REGULAR_RANK_1;
    sConfig.SamplingTime = ADC_SAMPLETIME_1CYCLE_5;
    HAL_ADC_ConfigChannel(&hadc1, &sConfig);

    sum = 0;
    for (i = 0; i < 4; i++)
    {
        HAL_ADC_Start(&hadc1);
        if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK)
            sum += HAL_ADC_GetValue(&hadc1);
        HAL_ADC_Stop(&hadc1);
    }
       g_humi_adc = (uint16_t)(sum / 4);
    if (HUMI_DRY_ADC_HIGH)
        g_humi = (uint16_t)((4095u - g_humi_adc) * 100u / 4095u);   /* 干高湿低 */
    else
        g_humi = (uint16_t)(g_humi_adc * 100u / 4095u);             /* 湿高干低 */

    /* ---- 一阶低通滤波:压住探针接触抖动 ---- */
    if (!humi_smooth_valid)          /* 首次读数直接采用,避免从 0 爬升 */
    {
        humi_smooth = g_humi;
        humi_smooth_valid = 1;
    }
    else
    {
        /* 历史占 7/8,新值占 1/8;想更平滑改 15/16,想更灵敏改 3/4 */
        humi_smooth = (uint16_t)(((uint32_t)humi_smooth * 7u + g_humi) / 8u);
    }
    g_humi = humi_smooth;
    /* ---- 切回光强通道,保证下次读取正确 ---- */
    sConfig.Channel = ADC_CHANNEL_1;
		HAL_ADC_ConfigChannel(&hadc1, &sConfig);
    /* ---- DS18B20 温度(流水线:读上次结果 + 启动下次转换) ---- */
    if (temp_warmup > 0)
    {
        temp_warmup--;
        ds18b20_read_result();        /* 读并丢弃(走完总线时序,但不更新 g_temp) */
    }
    else
    {
        g_temp = ds18b20_read_result();
    }
    ds18b20_start_conv();
    
}
