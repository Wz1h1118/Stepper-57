/**
 ****************************************************************************************************
 * @file        stepper.c
 * @brief       57 步进电机：固定 50% 占空比，TIM8_CH2 调频；DIR/ENA GPIO
 *
 * 行为与 2026.11.28 工程（Stepper_LocalKeys）同步：
 *   五档 40/70/100/130/160 rpm，60 rpm/s 斜坡，0 rpm 表示停止；
 *   换向必须先减速停车，再按最后选择的方向重新启动。
 ****************************************************************************************************
 */
#include "stepper.h"
#include "delay.h"

typedef enum
{
    STEPPER_STATE_IDLE = 0,
    STEPPER_STATE_RUN,
    STEPPER_STATE_DECEL
} stepper_state_t;

static stepper_state_t g_state = STEPPER_STATE_IDLE;
static uint8_t  g_selected_dir = 1;         /* 用户选择的方向（屏幕显示） */
static uint8_t  g_active_dir = 1;           /* PG6 已实际输出的方向 */
static uint8_t  g_pwm_started = 0;
static uint8_t  g_estop = 0;

static float    g_requested_rpm = 0.0f;     /* 设定转速，0 = 停止 */
static float    g_target_rpm = 0.0f;        /* 当前运动目标，减速时为 0 */
static float    g_current_rpm = 0.0f;       /* 斜坡后的实际设定转速 */

static uint8_t  g_pending_valid = 0;
static uint8_t  g_pending_forward = 1;
static float    g_pending_rpm = 0.0f;

/* 设定值允许 0（停止），运行值内部按 >=0.5rpm 处理。 */
static float Stepper_ClampSetRpm(float rpm)
{
    if (rpm < 0.0f) return 0.0f;
    if (rpm > STEPPER_MAX_RPM) return STEPPER_MAX_RPM;
    return rpm;
}

/* 只应在脉冲停止时调用：设置方向并记录实际输出方向。 */
static void Stepper_ApplyDirection(uint8_t forward)
{
    GPIO_WriteBit(STEPPER_DIR_GPIO_PORT,
                  STEPPER_DIR_GPIO_PIN,
                  forward ? STEPPER_DIR_FORWARD_LEVEL : STEPPER_DIR_REVERSE_LEVEL);
    g_active_dir = forward;
    g_selected_dir = forward;
}

static void Stepper_Enable(uint8_t enable)
{
#if STEPPER_USE_ENABLE
    BitAction level = enable ? STEPPER_ENABLE_LEVEL :
                      (STEPPER_ENABLE_LEVEL == Bit_SET ? Bit_RESET : Bit_SET);
    GPIO_WriteBit(STEPPER_EN_GPIO_PORT, STEPPER_EN_GPIO_PIN, level);
#else
    (void)enable;
#endif
}

/* rpm -> TIM8 ARR/CCR。计数频率 1MHz，固定 50% 占空比。 */
static void Stepper_ApplyFrequency(float rpm)
{
    float freq;
    uint32_t arr;
    uint32_t ccr;

    if (rpm < 0.5f) rpm = 0.5f;
    freq = rpm * (float)STEPPER_PULSES_PER_REV / 60.0f;
    if (freq < 1.0f) freq = 1.0f;

    arr = (uint32_t)((float)STEPPER_TIM_TICK_HZ / freq + 0.5f);
    if (arr < 3U) arr = 3U;             /* 最高约 250kHz，本工程实际不会到 */
    if (arr > 65535U) arr = 65535U;
    arr -= 1U;
    ccr = (arr + 1U) / 2U;

    TIM8->ARR = (uint16_t)arr;
    TIM8->CCR2 = (uint16_t)ccr;
}

/* 停止时把 PC7 切成普通输出并拉低，保证 PUL+ 空闲为低电平。 */
static void Stepper_PulPinLow(void)
{
    GPIO_InitTypeDef gpio_init_struct;

    gpio_init_struct.GPIO_Pin = STEPPER_PUL_GPIO_PIN;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(STEPPER_PUL_GPIO_PORT, &gpio_init_struct);
    GPIO_ResetBits(STEPPER_PUL_GPIO_PORT, STEPPER_PUL_GPIO_PIN);
}

static void Stepper_PulPinAf(void)
{
    GPIO_InitTypeDef gpio_init_struct;

    gpio_init_struct.GPIO_Pin = STEPPER_PUL_GPIO_PIN;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(STEPPER_PUL_GPIO_PORT, &gpio_init_struct);
}

static void Stepper_PwmStart(void)
{
    if (!g_pwm_started)
    {
        Stepper_PulPinAf();
        TIM8->CNT = 0U;
        TIM8->EGR = TIM_EGR_UG;        /* 立即装载 ARR/CCR 预装载值 */
        TIM8->SR = 0U;
        TIM_Cmd(TIM8, ENABLE);
        TIM_CtrlPWMOutputs(TIM8, ENABLE);
        g_pwm_started = 1;
    }
}

static void Stepper_PwmStop(void)
{
    if (g_pwm_started)
    {
        TIM_CtrlPWMOutputs(TIM8, DISABLE);
        TIM_Cmd(TIM8, DISABLE);
        g_pwm_started = 0;
    }
    Stepper_PulPinLow();
}

static void Stepper_StartMotion(uint8_t forward, float rpm)
{
    float req = Stepper_ClampSetRpm(rpm);

    if (req < 0.5f)
    {
        return;
    }

    Stepper_ApplyDirection(forward);
    Stepper_Enable(1);
    delay_us(STEPPER_DIR_SETUP_US);    /* 方向建立时间 */

    g_requested_rpm = req;
    g_target_rpm = req;
    g_current_rpm = 0.0f;              /* 从 0 开始按 60rpm/s 加速 */
    Stepper_ApplyFrequency(g_current_rpm);
    Stepper_PwmStart();
    g_state = STEPPER_STATE_RUN;
    g_estop = 0;
    g_pending_valid = 0;
}

void Stepper_Init(void)
{
    GPIO_InitTypeDef gpio_init_struct;
    TIM_TimeBaseInitTypeDef tim_base_struct;
    TIM_OCInitTypeDef tim_oc_struct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC | RCC_APB2Periph_GPIOG |
                           RCC_APB2Periph_TIM8, ENABLE);

    /* PC7 先输出低电平，启动后再切换为 TIM8_CH2 复用 */
    Stepper_PulPinLow();

    /* PG6 = DIR */
    gpio_init_struct.GPIO_Pin = STEPPER_DIR_GPIO_PIN;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(STEPPER_DIR_GPIO_PORT, &gpio_init_struct);

#if STEPPER_USE_ENABLE
    gpio_init_struct.GPIO_Pin = STEPPER_EN_GPIO_PIN;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(STEPPER_EN_GPIO_PORT, &gpio_init_struct);
#endif

    /* TIM8: 72MHz / 72 = 1MHz 计数，PWM1，50% 占空比 */
    TIM_TimeBaseStructInit(&tim_base_struct);
    tim_base_struct.TIM_Prescaler = (uint16_t)(STEPPER_TIM_PRESCALER - 1U);
    tim_base_struct.TIM_Period = 65535U;
    tim_base_struct.TIM_CounterMode = TIM_CounterMode_Up;
    tim_base_struct.TIM_ClockDivision = TIM_CKD_DIV1;
    tim_base_struct.TIM_RepetitionCounter = 0U;
    TIM_TimeBaseInit(TIM8, &tim_base_struct);

    TIM_OCStructInit(&tim_oc_struct);
    tim_oc_struct.TIM_OCMode = TIM_OCMode_PWM1;
    tim_oc_struct.TIM_OutputState = TIM_OutputState_Enable;
    tim_oc_struct.TIM_Pulse = 0U;
    tim_oc_struct.TIM_OCPolarity = TIM_OCPolarity_High;
    TIM_OC2Init(TIM8, &tim_oc_struct);

    TIM_OC2PreloadConfig(TIM8, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM8, ENABLE);
    TIM_CtrlPWMOutputs(TIM8, DISABLE);
    TIM_Cmd(TIM8, DISABLE);

    Stepper_PwmStop();
    Stepper_Enable(0);
    Stepper_ApplyDirection(1);
    g_state = STEPPER_STATE_IDLE;
    g_current_rpm = 0.0f;
    g_target_rpm = 0.0f;
    g_requested_rpm = 0.0f;            /* 复位后速度归零、保持停止 */
    g_estop = 0;
    g_pending_valid = 0;
}

void Stepper_Run(uint8_t forward, float rpm)
{
    float req = Stepper_ClampSetRpm(rpm);

    if (g_state == STEPPER_STATE_IDLE)
    {
        if (req < 0.5f) return;
        Stepper_StartMotion(forward, req);
        return;
    }

    if (g_state == STEPPER_STATE_RUN)
    {
        if (req < 0.5f)
        {
            Stepper_Stop();
            return;
        }

        if (forward == g_active_dir)
        {
            g_requested_rpm = req;
            g_target_rpm = req;
        }
        else
        {
            /* 先减速到 0，再换向，避免高速换向丢步 */
            g_requested_rpm = req;
            g_pending_valid = 1;
            g_pending_forward = forward;
            g_pending_rpm = req;
            g_target_rpm = 0.0f;
            g_state = STEPPER_STATE_DECEL;
        }
        return;
    }

    /* DECEL：普通停车锁定，启动命令不会撤销停车；
       换向减速中允许更新最终方向和速度。 */
    if (g_pending_valid)
    {
        g_requested_rpm = req;
        if (req < 0.5f)
        {
            g_pending_valid = 0;
        }
        else
        {
            g_pending_forward = forward;
            g_pending_rpm = req;
        }
    }
}

void Stepper_Stop(void)
{
    g_pending_valid = 0;
    g_target_rpm = 0.0f;
    if (g_state == STEPPER_STATE_RUN)
    {
        g_state = STEPPER_STATE_DECEL;
    }
}

void Stepper_EmergencyStop(void)
{
    Stepper_PwmStop();
    g_state = STEPPER_STATE_IDLE;
    g_current_rpm = 0.0f;
    g_target_rpm = 0.0f;
    g_pending_valid = 0;
    g_estop = 1;
}

/* 设定转速：0 表示停止。运行中改速按斜坡跟随；
   普通停车中只改设定，不撤销停车。 */
void Stepper_SetRpm(float rpm)
{
    float req = Stepper_ClampSetRpm(rpm);

    g_requested_rpm = req;

    if (g_state == STEPPER_STATE_RUN)
    {
        if (req < 0.5f)
        {
            Stepper_Stop();
        }
        else
        {
            g_target_rpm = req;
        }
    }
    else if (g_state == STEPPER_STATE_DECEL)
    {
        if (req < 0.5f)
        {
            g_pending_valid = 0;       /* 归零：取消换向后的重新启动 */
        }
        else if (g_pending_valid)
        {
            g_pending_rpm = req;
        }
    }
}

/* 只改变选择方向；PG6 在下一次启动时输出。 */
void Stepper_SetDirection(uint8_t forward)
{
    g_selected_dir = forward;
}

uint8_t Stepper_GetDirection(void)
{
    return g_selected_dir;
}

float Stepper_GetTargetRpm(void)
{
    return g_requested_rpm;
}

float Stepper_GetCurrentRpm(void)
{
    return g_current_rpm;
}

uint8_t Stepper_IsRunning(void)
{
    return (g_state != STEPPER_STATE_IDLE) ? 1U : 0U;
}

uint8_t Stepper_IsEStop(void)
{
    return g_estop;
}

/* 1ms 调用一次：线性加减速 + 更新 TIM8 频率 */
void Stepper_Task(void)
{
    float target;
    float step;

    if (g_state == STEPPER_STATE_IDLE)
    {
        if (g_pending_valid)
        {
            uint8_t fwd = g_pending_forward;
            float rpm = g_pending_rpm;
            g_pending_valid = 0;
            Stepper_StartMotion(fwd, rpm);
        }
        return;
    }

    target = (g_state == STEPPER_STATE_DECEL) ? 0.0f : g_target_rpm;
    step = (float)STEPPER_MAX_RPM / (float)STEPPER_ACCEL_MS;

    if (g_current_rpm < target)
    {
        g_current_rpm += step;
        if (g_current_rpm > target) g_current_rpm = target;
    }
    else if (g_current_rpm > target)
    {
        g_current_rpm -= step;
        if (g_current_rpm < target) g_current_rpm = target;
    }

    if (g_state == STEPPER_STATE_DECEL && g_current_rpm <= 0.01f)
    {
        g_current_rpm = 0.0f;
        Stepper_PwmStop();
        g_state = STEPPER_STATE_IDLE;

        if (g_pending_valid)
        {
            uint8_t fwd = g_pending_forward;
            float rpm = g_pending_rpm;
            g_pending_valid = 0;
            Stepper_StartMotion(fwd, rpm);
        }
        return;
    }

    Stepper_ApplyFrequency(g_current_rpm);
}
