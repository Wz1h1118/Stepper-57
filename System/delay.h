#ifndef __DELAY_H
#define __DELAY_H

#include "stm32f10x.h"

void delay_init(void);
void delay_us(uint32_t us);
void delay_ms(uint16_t ms);

/* 与 F407 版保持同名，便于按键/屏幕模块共用 */
uint32_t HAL_GetTick(void);

#endif
