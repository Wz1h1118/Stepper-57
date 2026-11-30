# Stepper57_HMI_F103（STM32F103ZE 精英板）

功能与 `Stepper57_HMI` 一致：TJC 串口屏 + 板载按键控制 DM542 + 5718HB5401。
本工程使用 **STM32F1 标准外设库（StdPeriph）**，不是 HAL。

## 引脚

| 功能 | STM32F103ZE |
|---|---|
| 脉冲 | **PC7 / TIM8_CH2** → DM542 PUL+ |
| 方向 | **PG6** → DM542 DIR+ |
| 信号地 | GND → PUL−、DIR−（共阴） |
| 使能 | PC6（默认不启用） |
| 串口屏 | USART3：PB10=TX、PB11=RX，115200 |
| 调试串口 | USART1：PA9=TX、PA10=RX，115200 |
| KEY_UP | PA0，高有效 |
| KEY1 | PE3，低有效 |
| KEY0 | PE4，低有效 |
| LED0 红 | PB5（运行亮） |
| LED1 绿 | PE5（屏幕急停时亮；三键本地模式基本不用） |

> 精英板 LED 引脚按 PB5/PE5 配置；如果实物不同，只改 `Hardware/led.h`。

## 参数

- 系统时钟 72MHz，TIM8 计数 1MHz（PSC=72）
- **1600 脉冲/圈**：DM542 SW5~SW8 = **OFF OFF ON ON**
- 五档：0 / 40 / 70 / 100 / 130 / 160 rpm，斜率 60 rpm/s

## 按键

| 按键 | 功能 |
|---|---|
| KEY_UP | 0→40→70→100→130→160→0 rpm 循环（只改设定，不启动） |
| KEY1 | 停止时启动；运行/换向中减速停车 |
| KEY0 | 选择另一方向；运行中先停车再换向 |

> 精英板只有这三个键，没有独立急停键；需要快速停止时按 KEY1 减速停车。

上电后速度 0、保持停止；上电按住的键要先释放。

## 串口屏协议

| 命令 | 作用 |
|---|---|
| `RPM:0~160` | 设定目标转速（0 = 停止），按 FWD/REV 启动 |
| `START` / `FWD` / `REV` | 按当前方向启动（速度必须 >0） |
| `STOP` | 减速停车 |
| `ESTOP` | 立即停脉冲 |

回写对象：`t0` 状态、`t2` 方向、`n0` 当前斜坡转速。屏幕初始 `t4` 建议 40。

## 编译 / 烧录

Keil 打开 `Project.uvprojx`，器件 **STM32F103ZE**：

- 编译：Rebuild，输出 `Output/Stepper57_F103.hex`
- 下载：`Options → Debug` 选择 **CMSIS-DAP Debugger** → SW → Download

命令行已实测（ATK-HS-V3-CMSIS-DAP）：

```text
python -m pyocd flash -t stm32f103rc -f 1M -e chip Output/Stepper57_F103.hex
```

> pyOCD 内置只有 `stm32f103rc` 目标；F103ZE 同属高密度器件，烧写/运行没问题。
> 用 Keil 时选 `STM32F103ZE` 更准确。
