#include "delay.h"

static volatile uint32_t s_ms_tick = 0U;

/* SysTick 1ms 中断：提供 HAL_GetTick 的毫秒时基 */
void SysTick_Handler(void)
{
    s_ms_tick++;
}

uint32_t HAL_GetTick(void)
{
    return s_ms_tick;
}

void delay_init(void)
{
    (void)SysTick_Config(SystemCoreClock / 1000U);
}

/* 短时间微秒延时：临时借用 SysTick，结束后恢复 1ms 中断配置 */
void delay_us(uint32_t us)
{
    uint32_t old_load = SysTick->LOAD;
    uint32_t old_ctrl = SysTick->CTRL;

    SysTick->CTRL = 0U;
    SysTick->LOAD = (SystemCoreClock / 1000000U) * us;
    SysTick->VAL = 0U;
    SysTick->CTRL = 0x00000005U;             /* HCLK，启动，不开中断 */
    while ((SysTick->CTRL & 0x00010000U) == 0U)
    {
    }
    SysTick->CTRL = 0U;
    SysTick->LOAD = old_load;
    SysTick->VAL = 0U;
    SysTick->CTRL = old_ctrl;                /* 恢复 1ms 中断 */
}

void delay_ms(uint16_t ms)
{
    while (ms--)
    {
        delay_us(1000U);
    }
}
