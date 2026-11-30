/**
 ****************************************************************************************************
 * @file        hmi.c
 * @brief       串口屏通信：接收 ASCII 行命令，状态回写到 TJC 控件
 *
 * 屏幕 -> 单片机（每条以 \r\n 结尾）：
 *   START / STOP / FWD / REV / ESTOP
 *   RPM:100（0~160，0 表示停止）
 *
 * 单片机 -> 屏幕：TJC 指令，自动追加 0xFF 0xFF 0xFF
 ****************************************************************************************************
 */
#include "hmi.h"
#include "stepper.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static char     g_rx_buf[64];
static volatile uint8_t g_rx_len = 0;
static char     g_line_buf[64];
static volatile uint8_t g_line_ready = 0;

static int32_t  g_last_rpm_shown = -9999;
static char     g_last_state[12] = "";
static char     g_last_dir[6] = "";

static void HMI_SendBytes(const uint8_t *data, uint16_t len)
{
    uint16_t i;

    for (i = 0U; i < len; i++)
    {
        while (USART_GetFlagStatus(USART3, USART_FLAG_TXE) == RESET)
        {
        }
        USART_SendData(USART3, data[i]);
    }
}

static void HMI_SendCmd(const char *cmd)
{
    char buf[96];
    int n = snprintf(buf, sizeof(buf) - 3, "%s", cmd);
    if (n < 0) return;
    if (n > (int)sizeof(buf) - 4) n = (int)sizeof(buf) - 4;
    buf[n++] = (char)0xFF;
    buf[n++] = (char)0xFF;
    buf[n++] = (char)0xFF;
    HMI_SendBytes((const uint8_t *)buf, (uint16_t)n);
}

static void HMI_SendText(const char *obj, const char *text)
{
    char buf[80];
    (void)snprintf(buf, sizeof(buf), "%s.txt=\"%s\"", obj, text);
    HMI_SendCmd(buf);
}

static void HMI_SendNum(const char *obj, int32_t value)
{
    char buf[48];
    (void)snprintf(buf, sizeof(buf), "%s.val=%d", obj, (int)value);
    HMI_SendCmd(buf);
}

void HMI_Init(void)
{
    GPIO_InitTypeDef gpio_init_struct;
    USART_InitTypeDef usart_init_struct;
    NVIC_InitTypeDef nvic_init_struct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);

    /* PB10 = USART3_TX，PB11 = USART3_RX */
    gpio_init_struct.GPIO_Pin = GPIO_Pin_10;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio_init_struct);

    gpio_init_struct.GPIO_Pin = GPIO_Pin_11;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOB, &gpio_init_struct);

    usart_init_struct.USART_BaudRate = 115200;
    usart_init_struct.USART_WordLength = USART_WordLength_8b;
    usart_init_struct.USART_StopBits = USART_StopBits_1;
    usart_init_struct.USART_Parity = USART_Parity_No;
    usart_init_struct.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart_init_struct.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART3, &usart_init_struct);

    USART_ITConfig(USART3, USART_IT_RXNE, ENABLE);
    USART_Cmd(USART3, ENABLE);

    nvic_init_struct.NVIC_IRQChannel = USART3_IRQn;
    nvic_init_struct.NVIC_IRQChannelPreemptionPriority = 2U;
    nvic_init_struct.NVIC_IRQChannelSubPriority = 2U;
    nvic_init_struct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic_init_struct);

    /* 屏幕可能需要 1s 左右启动；这里先发一次，HMI_Report 会持续刷新 */
    HMI_SendCmd("page 0");
    HMI_SendText("t0", "STOP");
    HMI_SendText("t2", "FWD");
    HMI_SendText("t4", "40");
    HMI_SendNum("n0", 0);
}

static void HMI_HandleLine(char *cmd)
{
    /* 去掉前导空格 */
    while (*cmd == ' ' || *cmd == '\t') cmd++;
    if (*cmd == '\0') return;

    if (strcmp(cmd, "START") == 0)
    {
        Stepper_Run(Stepper_GetDirection(), Stepper_GetTargetRpm());
    }
    else if (strcmp(cmd, "STOP") == 0)
    {
        Stepper_Stop();
    }
    else if (strcmp(cmd, "FWD") == 0)
    {
        Stepper_SetDirection(1);
        Stepper_Run(1, Stepper_GetTargetRpm());
    }
    else if (strcmp(cmd, "REV") == 0)
    {
        Stepper_SetDirection(0);
        Stepper_Run(0, Stepper_GetTargetRpm());
    }
    else if (strcmp(cmd, "ESTOP") == 0)
    {
        Stepper_EmergencyStop();
    }
    else if (strncmp(cmd, "RPM:", 4) == 0)
    {
        int v = atoi(cmd + 4);
        if (v < 0) v = 0;
        if (v > (int)STEPPER_MAX_RPM) v = (int)STEPPER_MAX_RPM;

        Stepper_SetRpm((float)v);          /* 只设定目标转速；按 FWD/REV 才启动，0 = 停止 */
    }
    else if (strcmp(cmd, "PING") == 0)
    {
        HMI_SendText("t3", "PONG");
    }
    else
    {
        HMI_SendText("t3", "BAD CMD");
    }
}

void HMI_Task(void)
{
    char local[64];

    if (!g_line_ready) return;

    __disable_irq();
    memcpy(local, g_line_buf, sizeof(local));
    local[sizeof(local) - 1] = '\0';
    g_line_ready = 0;
    __enable_irq();

    HMI_HandleLine(local);
}

void HMI_Report(void)
{
    const char *state_str;
    const char *dir_str;
    int32_t rpm_now = (int32_t)(Stepper_GetCurrentRpm() + 0.5f);

    if (Stepper_IsEStop())
    {
        state_str = "ESTOP";
    }
    else if (Stepper_IsRunning())
    {
        state_str = (Stepper_GetDirection() != 0) ? "FWD" : "REV";
    }
    else
    {
        state_str = "STOP";
    }
    dir_str = (Stepper_GetDirection() != 0) ? "FWD" : "REV";

    if (strcmp(state_str, g_last_state) != 0)
    {
        strncpy(g_last_state, state_str, sizeof(g_last_state) - 1);
        g_last_state[sizeof(g_last_state) - 1] = '\0';
        HMI_SendText("t0", state_str);
    }

    if (strcmp(dir_str, g_last_dir) != 0)
    {
        strncpy(g_last_dir, dir_str, sizeof(g_last_dir) - 1);
        g_last_dir[sizeof(g_last_dir) - 1] = '\0';
        HMI_SendText("t2", dir_str);
    }

    if (rpm_now != g_last_rpm_shown)
    {
        g_last_rpm_shown = rpm_now;
        HMI_SendNum("n0", rpm_now);
    }
}

/* USART3 接收中断：逐字节收，\r\n 分帧 */
void USART3_IRQHandler(void)
{
    if (USART_GetITStatus(USART3, USART_IT_RXNE) != RESET)
    {
        uint8_t c = (uint8_t)USART_ReceiveData(USART3);

        if (c == 0xFF)
        {
            /* TJC 指令结束符，忽略 */
        }
        else if (c == '\r' || c == '\n')
        {
            if (g_rx_len > 0U)
            {
                memcpy(g_line_buf, g_rx_buf, g_rx_len);
                g_line_buf[g_rx_len] = '\0';
                g_line_ready = 1U;
                g_rx_len = 0U;
            }
        }
        else if (g_rx_len < (sizeof(g_rx_buf) - 1U))
        {
            g_rx_buf[g_rx_len++] = (char)c;
        }

        USART_ClearITPendingBit(USART3, USART_IT_RXNE);
    }

    if (USART_GetFlagStatus(USART3, USART_FLAG_ORE) != RESET)
    {
        (void)USART_ReceiveData(USART3);   /* 读 SR+DR 清溢出标志 */
        g_rx_len = 0U;
    }
}
