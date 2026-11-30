/**
 ****************************************************************************************************
 * @file        stepper.h
 * @brief       57 步进电机脉冲/方向控制（STM32F103ZE，TIM8_CH2 + GPIO）
 *
 * 硬件：DM542 + 5718HB5401（57 两相 1.8°，4.4A，3.1N·m）
 * 接线（共阴接法，PUL-/DIR- 接 GND）：
 *   PC7  TIM8_CH2  -> DM542 PUL+
 *   PG6  GPIO      -> DM542 DIR+
 *   PC6  GPIO      -> DM542 ENA-（默认不启用）
 ****************************************************************************************************
 */
#ifndef __STEPPER_H
#define __STEPPER_H

#include "stm32f10x.h"

/*------------------------------ 机械/驱动器参数 ------------------------------*/
#define STEPPER_FULL_STEPS_PER_REV   200U        /* 57 两相步进 1.8°，整步 200 步/圈 */
#define STEPPER_MICROSTEP            8U          /* DM542: 1600 脉冲/圈 = SW5 OFF,SW6 OFF,SW7 ON,SW8 ON */
#define STEPPER_PULSES_PER_REV       (STEPPER_FULL_STEPS_PER_REV * STEPPER_MICROSTEP)

#define STEPPER_MAX_RPM              160.0f      /* 五档最高 160rpm */
#define STEPPER_MIN_RPM              0.5f        /* 运行中最小转速，0 表示停止 */
#define STEPPER_START_RPM            0.0f        /* 从 0 开始按斜坡加速 */
#define STEPPER_ACCEL_MS             2667U       /* 160rpm / 60rpm/s ≈ 2.67s */

/* 本地按键五档：0、40、70、100、130、160 rpm */
#define STEPPER_PRESET_MIN_RPM       40.0f
#define STEPPER_PRESET_STEP_RPM      30.0f

#define STEPPER_DIR_SETUP_US         20U         /* 改方向后等待时间（us） */

/*------------------------------ 引脚定义 ------------------------------------*/
#define STEPPER_PUL_GPIO_PORT        GPIOC
#define STEPPER_PUL_GPIO_PIN         GPIO_Pin_7
#define STEPPER_DIR_GPIO_PORT        GPIOG
#define STEPPER_DIR_GPIO_PIN         GPIO_Pin_6

#define STEPPER_USE_ENABLE           0
#define STEPPER_EN_GPIO_PORT         GPIOC
#define STEPPER_EN_GPIO_PIN          GPIO_Pin_6

/* 方向/使能有效电平：若实际方向相反，只改这里 */
#define STEPPER_DIR_FORWARD_LEVEL    Bit_SET
#define STEPPER_DIR_REVERSE_LEVEL    Bit_RESET
#define STEPPER_ENABLE_LEVEL         Bit_RESET

/* TIM8 时钟：APB2 72MHz，PSC=72 后计数频率 1MHz */
#define STEPPER_TIM_CLK_HZ           72000000UL
#define STEPPER_TIM_PRESCALER        72UL
#define STEPPER_TIM_TICK_HZ          (STEPPER_TIM_CLK_HZ / STEPPER_TIM_PRESCALER)

/*------------------------------ 接口 ----------------------------------------*/
void Stepper_Init(void);
void Stepper_Run(uint8_t forward, float rpm);
void Stepper_Stop(void);
void Stepper_EmergencyStop(void);
void Stepper_SetRpm(float rpm);
void Stepper_SetDirection(uint8_t forward);
uint8_t Stepper_GetDirection(void);
float Stepper_GetTargetRpm(void);
float Stepper_GetCurrentRpm(void);
uint8_t Stepper_IsRunning(void);
uint8_t Stepper_IsEStop(void);
void Stepper_Task(void);

#endif
