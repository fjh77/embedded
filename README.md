# STM32 多传感器 LoRa 环境监测系统

基于 **STM32F103 + FreeRTOS + LoRa** 的多传感器无线环境监测终端:实时采集**光强、土壤湿度、温度**三项环境参数,本地 **OLED 双页面显示 + 阈值报警并计数**,通过 **LoRa 半双工**无线远传到 **Python 上位机**,上位机可远程控制 LED/蜂鸣器并查看报警状态与次数。

---

## 一、功能特性

| 功能 | 说明 |
|---|---|
| **三路采集** | 光强 lux(GL5516)、湿度 %RH(LM393)、温度 °C(DS18B20,12 位精度) |
| **本地显示** | OLED(SSD1306)双页面:传感器状态页 / 报警次数页,KEY1 切换 |
| **阈值报警** | 温度>35°C→蜂鸣器+LED2、湿度>45%→LED3、光照>1000lux→LED1;均带**滞回防抖 + 次数累计** |
| **一键撤防** | KEY2 清除报警并撤防(计数保留,回到正常值后才重新报警) |
| **无线远传** | LoRa 433MHz 半双工,GET_SENSOR 合并协议上报数值+状态+次数 |
| **远程控制** | 上位机开关 LED1/LED2/LED3/BUZZER,实时状态灯(绿=正常/红=报警) |
| **可靠通信** | 发送互斥 + AUX 忙检测 + 接收环形队列 + 信号量唤醒 + 上位机一问一答 |

---

## 二、系统架构

```
[应用层]   cmd(命令协议) | alarm(报警+计数+撤防) | key(按键/页面) | sensor(采集)
[驱动层]   ds18b20 | oled | lr22_lora
[系统层]   FreeRTOS(双任务:采集/命令) | HAL 库(ADC/I2C/USART/DMA)
[硬件层]   STM32F103 + 3 传感器 + OLED + LoRa + 按键
```

**双任务设计**:低优先级 SensorTask 负责采集与显示,高优先级 CmdTask 用信号量挂起等待命令——传感器读取再慢也不影响指令应答实时性。

---

## 三、硬件组成与接线

| 外设 | 引脚 | 说明 |
|---|---|---|
| GL5516 光敏模块 AO | PA1(ADC1_IN1) | 模拟电压→lux,幂律公式 |
| LM393 土壤湿度模块 AO | PA2(ADC1_IN2) | 模拟电压→%RH,一阶滤波 |
| DS18B20 温度 | PA7(开漏+上拉 4.7kΩ) | 1-Wire,12 位 0.0625°C,非阻塞流水线 |
| OLED SSD1306 | PB6(SCL)/PB7(SDA) | 硬件 I2C1,400kHz |
| LoRa 模块 | USART3 PB10/PB11,AUX=PB14,M0/M1=PB8/PB9 | 9600/8/N/1,透明传输 |
| KEY1 / KEY2 | PB12 / PB13 | 切页 / 撤防(输入上拉,按下低电平) |
| LED1/LED2/LED3 | PA8 / PA4 / PA5 | 报警指示(低电平有效由 GPIO 配置) |
| BUZZER | PA11 | 超温报警 |

> 传感器模块 VCC 一律接 **3.3V**(接 5V 会导致 AO 超出 ADC 量程)。

---

## 四、上位机使用

`Tools/lora_debug_host.py`(Python 3 + tkinter + pyserial)

```powershell
pip install pyserial
python D:\Test2\LORA_BUZZER_LED_pro\Tools\lora_debug_host.py
```

**功能**:串口连接(9600/8/N/1)、设备控制开关(LED/BUZZER)、传感器状态显示(数值+正常/报警状态灯)、报警次数显示、自动轮询(同步模式一问一答 + 发送节流)。

**协议(GET_SENSOR 应答)**:
```
LIGHT:<lux>,HUMI:<rh>,TEMP:<x.x>,TA:<0/1>,HA:<0/1>,LA:<0/1>,TC:<n>,HC:<n>,LC:<n>
```

---

## 五、编译烧录

1. 使用 **STM32CubeMX** 打开 `LORA.ioc`(确认 FreeRTOS:双任务 + 信号量 `lora_rx_sem` + 互斥锁 `lora_tx_mutex`);
2. 用 **Keil MDK5** 打开 `MDK-ARM/LORA.uvprojx`,编译(ARMCC V5);
3. 烧录 `LORA.axf`,LoRa 模块参数(透明传输、LEVEL2、同信道)需与上位机端一致(可用 `+++` 进 AT 模式配置)。

---

## 六、目录结构

```
LORA_BUZZER_LED_pro/
├── APP/          alarm·cmd·key·sensor(应用逻辑,模块化)
├── Board/        ds18b20·lr22_lora·oled(驱动层)
├── Core/         CubeMX 生成(main/freertos/gpio/adc/i2c/usart)
├── MDK-ARM/      Keil 工程
├── Tools/        lora_debug_host.py(上位机)
├── docs/         技术总结与答辩指南(12 份文档)
├── LORA.ioc      CubeMX 工程
└── .gitignore    忽略 token、编译产物等
```

---

## 七、文档(docs/)

| 文档 | 内容 |
|---|---|
| 全案解析与答辩指南 v2 | 项目全景 + 答辩素材 |
| 项目问题集与解决方案 | 11 个技术问题的完整复盘 |
| 项目开发历程与决策记录 | 从需求到成型的完整时间线 |
| 项目介绍稿 / 短视频脚本 | 面试/视频话术 |
| 新手教程系列 | 信号量与队列 / 互斥锁 / 帧协议与CRC8 / Heap / OLED / 任务调度 / 中断安全 |

---

## 八、关键设计点

- **实时性**:双任务 + 信号量中断唤醒,命令应答不阻塞;
- **半双工**:发送互斥 + AUX 忙检测(等模块空闲、等空中发完)+ 上位机一问一答;
- **可靠性**:接收 4 帧环形队列防覆盖;I2C 失败自愈;有界空循环延时防死锁;
- **稳定性**:报警带滞回防抖;DS18B20 上电预热丢弃默认 85°C;OLED 批量写 + 400kHz + 刷新节流。

---

*作者: FJH77 · 基于 STM32F103C8T6 / FreeRTOS / LoRa(433MHz)*
