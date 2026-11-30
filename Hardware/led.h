#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"

/* ATK-DNF103 精英板：DS0=PB5（红），DS1=PE5（绿），低电平点亮 */
#define LED0_GPIO_PORT          GPIOB
#define LED0_GPIO_PIN           GPIO_Pin_5
#define LED1_GPIO_PORT          GPIOE
#define LED1_GPIO_PIN           GPIO_Pin_5

/* x=1 熄灭，x=0 点亮（与 F407 工程用法一致） */
#define LED0(x)   do{ (x) ? GPIO_SetBits(LED0_GPIO_PORT, LED0_GPIO_PIN) : \
                            GPIO_ResetBits(LED0_GPIO_PORT, LED0_GPIO_PIN); }while(0)
#define LED1(x)   do{ (x) ? GPIO_SetBits(LED1_GPIO_PORT, LED1_GPIO_PIN) : \
                            GPIO_ResetBits(LED1_GPIO_PORT, LED1_GPIO_PIN); }while(0)

void led_init(void);

#endif
