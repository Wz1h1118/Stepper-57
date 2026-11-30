/**
 ****************************************************************************************************
 * @file        main.c
 * @brief       STM32F103ZE + DM542 + 淘晶驰串口屏
 *
 * 控制方式：
 *   串口屏设定目标转速、启动/停止、正反转、急停；
 *   TIM8_CH2（PC7）输出 50% 方波，频率随目标转速变化；
 *   PG6 输出方向，PC6 输出使能（可选）。
 *
 * 板载按键：
 *   KEY_UP 0→40→70→100→130→160→0 rpm 循环（只改设定）
 *   KEY1   停止时启动；运行/换向中减速停车
 *   KEY0   换向；运行中先停车再换向
 ****************************************************************************************************
 */
#include "stm32f10x.h"
#include "misc.h"
#include "delay.h"
#include "usart.h"
#include "led.h"
#include "stepper.h"
#include "hmi.h"
#include "key.h"
#include <stdio.h>

int main(void)
{
    uint32_t last_1ms;
    uint32_t last_report;
    uint8_t key;

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    delay_init();                      /* SysTick 1ms 时基 + DWT 微秒延时 */
    usart_init(115200);

    led_init();
    Key_Init();
    Stepper_Init();
    HMI_Init();

    printf("\r\nStepper57_HMI_F103 ready, USART1 debug 115200\r\n");
    printf("PUL=PC7/TIM8_CH2, DIR=PG6, ENA=PC6\r\n");
    printf("HMI=USART3 PB10/PB11 115200\r\n");

    last_1ms = HAL_GetTick();
    last_report = last_1ms;

    while (1)
    {
        uint32_t now = HAL_GetTick();

        if ((now - last_1ms) >= 1U)
        {
            last_1ms = now;

            Stepper_Task();
            HMI_Task();

            key = Key_Scan();

            if (key == 4)                          /* KEY_UP/PA0：0→40→70→100→130→160→0 循环，只改设定 */
            {
                float set_rpm = Stepper_GetTargetRpm();

                if (set_rpm < 0.5f)
                {
                    set_rpm = STEPPER_PRESET_MIN_RPM;          /* 0 → 40 */
                }
                else if (set_rpm >= STEPPER_MAX_RPM)
                {
                    set_rpm = 0.0f;                            /* 160 → 0，减速停车 */
                }
                else
                {
                    set_rpm += STEPPER_PRESET_STEP_RPM;        /* 40→70→100→130→160 */
                }
                Stepper_SetRpm(set_rpm);
            }
            else if (key == 2)                     /* KEY1/PE3：停止时启动；运行/换向中减速停车 */
            {
                if (Stepper_IsRunning())
                {
                    Stepper_Stop();
                }
                else if (Stepper_GetTargetRpm() >= 0.5f)
                {
                    Stepper_Run(Stepper_GetDirection(), Stepper_GetTargetRpm());
                }
            }
            else if (key == 1)                     /* KEY0/PE4：换向；运行中先停车再换向 */
            {
                uint8_t next_dir = Stepper_GetDirection() ? 0 : 1;

                Stepper_SetDirection(next_dir);

                if (Stepper_IsRunning())
                {
                    Stepper_Run(next_dir, Stepper_GetTargetRpm());
                }
            }
        }

        if ((now - last_report) >= 200U)
        {
            last_report = now;
            HMI_Report();
        }

        LED0((Stepper_IsRunning() ? 0 : 1));         /* 运行亮红灯 */
        LED1((Stepper_IsEStop() ? 0 : 1));           /* 急停亮绿灯 */

        __WFI();
    }
}
