#include "led.h"

void led_init(void)
{
    GPIO_InitTypeDef gpio_init_struct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB | RCC_APB2Periph_GPIOE, ENABLE);

    gpio_init_struct.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;

    gpio_init_struct.GPIO_Pin = LED0_GPIO_PIN;
    GPIO_Init(LED0_GPIO_PORT, &gpio_init_struct);

    gpio_init_struct.GPIO_Pin = LED1_GPIO_PIN;
    GPIO_Init(LED1_GPIO_PORT, &gpio_init_struct);

    LED0(1);
    LED1(1);
}
