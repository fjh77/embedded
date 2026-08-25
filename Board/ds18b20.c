#include "ds18b20.h"
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

/* ===== DQ 引脚操作(PA7,label=DS18B20_DQ) ===== */
#define DQ_WRITE(v)  HAL_GPIO_WritePin(DS18B20_DQ_GPIO_Port, DS18B20_DQ_Pin, \
                                       (v) ? GPIO_PIN_SET : GPIO_PIN_RESET)
#define DQ_READ()    HAL_GPIO_ReadPin(DS18B20_DQ_GPIO_Port, DS18B20_DQ_Pin)

/* ===== 有界 us 延时:空循环实现,不会死循环 ===== */
static void delay_us(uint32_t us)
{
    volatile uint32_t n = us * (SystemCoreClock / 4000000U);
    while (n--) { }
}

/* ===== 复位/存在检测:返回 0=有器件,1=无 ===== */
static uint8_t ds18b20_reset(void)
{
    uint8_t dat;
    DQ_WRITE(1); delay_us(10);        /* 恢复 >1us */
    DQ_WRITE(0); delay_us(500);       /* 主机拉低 >480us */
    DQ_WRITE(1); delay_us(60);        /* 释放,等待从机应答 */
    dat = DQ_READ();                  /* 0=存在,1=无 */
    delay_us(500);                    /* 释放后延时 >480us */
    return dat;
}

/* ===== 读 1 bit ===== */
static uint8_t ds18b20_read_bit(void)
{
    uint8_t dat = 0;
    DQ_WRITE(0); delay_us(1);         /* 拉低 >1us */
    DQ_WRITE(1); delay_us(9);         /* 释放,15us 内采样 */
    dat = DQ_READ();
    delay_us(50);                     /* 保证读周期 >60us */
    DQ_WRITE(1); delay_us(4);
    return dat;
}

/* ===== 读 1 字节 ===== */
static uint8_t ds18b20_read_byte(void)
{
    uint8_t i, dat = 0;
    for (i = 0; i < 8; i++)
    {
        dat >>= 1;
        if (ds18b20_read_bit()) dat |= 0x80;
    }
    DQ_WRITE(1);
    return dat;
}

/* ===== 写 1 bit ===== */
static void ds18b20_write_bit(uint8_t dat)
{
    DQ_WRITE(0); delay_us(1);         /* 拉低 >1us */
    DQ_WRITE(dat); delay_us(59);      /* 数据有效 >60us */
    DQ_WRITE(1); delay_us(4);         /* 恢复 >1us */
}

/* ===== 写 1 字节 ===== */
static void ds18b20_write_byte(uint8_t dat)
{
    uint8_t i;
    for (i = 0; i < 8; i++)
    {
        ds18b20_write_bit(dat & 0x01);
        dat >>= 1;
    }
    DQ_WRITE(1);
}

void ds18b20_init(void)
{
    DQ_WRITE(1);              /* 总线释放 */
    ds18b20_start_conv();     /* 上电先启动一次,让第一轮循环就能读到结果 */
}

/* ===== 启动温度转换(12 位,后台进行,立即返回) ===== */
void ds18b20_start_conv(void)
{
    taskENTER_CRITICAL();
    if (ds18b20_reset()) { taskEXIT_CRITICAL(); return; }   /* 无器件 */
    ds18b20_write_byte(0xCC);   /* 跳过 ROM */
    ds18b20_write_byte(0x44);   /* 启动 12 位转换(750ms) */
    taskEXIT_CRITICAL();
}

/* ===== 读上次转换结果(12 位,0.0625°C/LSB,返回 ×10) ===== */
int16_t ds18b20_read_result(void)
{
    int16_t raw;
    uint8_t low, high;

    taskENTER_CRITICAL();
    if (ds18b20_reset()) { taskEXIT_CRITICAL(); return 0x7FFF; }
    ds18b20_write_byte(0xCC);
    ds18b20_write_byte(0xBE);   /* 读暂存器 */
    low  = ds18b20_read_byte();
    high = ds18b20_read_byte();
    taskEXIT_CRITICAL();

    raw = (int16_t)((high << 8) | low);
    return (int16_t)((raw * 10 + 8) / 16);
}
