#include "key.h"
#include "delay.h"

void Key_Init(void)
{
    GPIO_InitTypeDef gpio_init_struct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOE, ENABLE);

    gpio_init_struct.GPIO_Mode = GPIO_Mode_IPU;      /* KEY0/KEY1 低有效 */
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;

    gpio_init_struct.GPIO_Pin = KEY0_GPIO_PIN;
    GPIO_Init(KEY0_GPIO_PORT, &gpio_init_struct);

    gpio_init_struct.GPIO_Pin = KEY1_GPIO_PIN;
    GPIO_Init(KEY1_GPIO_PORT, &gpio_init_struct);

    gpio_init_struct.GPIO_Mode = GPIO_Mode_IPD;      /* WK_UP 高有效 */
    gpio_init_struct.GPIO_Pin = WKUP_GPIO_PIN;
    GPIO_Init(WKUP_GPIO_PORT, &gpio_init_struct);
}

uint8_t Key_Scan(void)
{
    static uint8_t  last_key = 0;
    static uint8_t  key_armed = 0;     /* 稳定释放后才允许下一次按下 */
    static uint32_t last_tick = 0;
    uint8_t key = 0;
    uint32_t now = HAL_GetTick();

    if (GPIO_ReadInputDataBit(KEY0_GPIO_PORT, KEY0_GPIO_PIN) == Bit_RESET)
    {
        key = 1;
    }
    else if (GPIO_ReadInputDataBit(KEY1_GPIO_PORT, KEY1_GPIO_PIN) == Bit_RESET)
    {
        key = 2;
    }
    else if (GPIO_ReadInputDataBit(WKUP_GPIO_PORT, WKUP_GPIO_PIN) == Bit_SET)
    {
        key = 4;
    }

    if (key == 0)
    {
        last_key = 0;
        key_armed = 1;                 /* 上电按住的键必须先释放 */
    }
    else if (key != last_key && key_armed && (now - last_tick) >= 20U)
    {
        last_key = key;
        last_tick = now;
        key_armed = 0;                 /* 按住不连发 */
        return key;
    }

    return 0;
}
