#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"

/* 精英板板载按键：只有 KEY0=PE4，KEY1=PE3，WK_UP=PA0 */
#define KEY0_GPIO_PORT       GPIOE
#define KEY0_GPIO_PIN        GPIO_Pin_4
#define KEY1_GPIO_PORT       GPIOE
#define KEY1_GPIO_PIN        GPIO_Pin_3
#define WKUP_GPIO_PORT       GPIOA
#define WKUP_GPIO_PIN        GPIO_Pin_0

void Key_Init(void);
uint8_t Key_Scan(void);

#endif
