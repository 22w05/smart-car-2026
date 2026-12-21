#include "Servo.h"
#include "tim.h"

/**
 * 本文件按引脚和通道描述接线。腿部左右方向需要对照实物确认，原头文件与实现的左右标记相反。
 * 计数频率为 1 MHz，比较值等于高电平微秒数。以 90 度为例，脉宽为 1500 微秒，占周期的 7.5%。
 * 四腿按逻辑角度 45 至 135 度换算。插值起点取上一次指令的脉宽，无法测得实际轴位置。
 */


/**
 * 1 号前腿（PA10）输出使用 TIM1_CH3。Compare 是计数值，每个计数对应 1 微秒，周期为 20000 微秒。
 */
void PWM_SetCompare1(uint16_t Compare)
{
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, Compare);
}
/**
 * 2 号后腿（PA8）输出使用 TIM1_CH1。Compare 是计数值，每个计数对应 1 微秒，周期为 20000 微秒。
 */
void PWM_SetCompare2(uint16_t Compare)
{
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, Compare);
}
/**
 * 3 号前腿（PA11）输出使用 TIM1_CH4。Compare 是计数值，每个计数对应 1 微秒，周期为 20000 微秒。
 */
void PWM_SetCompare3(uint16_t Compare)
{
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, Compare);
}
/**
 * 4 号后腿（PA9）输出使用 TIM1_CH2。Compare 是计数值，每个计数对应 1 微秒，周期为 20000 微秒。
 */
void PWM_SetCompare4(uint16_t Compare)
{
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, Compare);
}
/**
 * 5 号尾巴（PA15）输出使用 TIM2_CH1。Compare 是计数值，每个计数对应 1 微秒，周期为 20000 微秒。
 */
void PWM_SetCompare5(uint16_t Compare)
{
	__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, Compare);
}


/**
 * 同时使用两个定时器的五路输出。启动时比较值由定时器初始化代码设为 0，直到动作层首次写入目标值。
 */
void Servo_Init(void)
{

	HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
	HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
	HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);
	HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_4);
	HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
}


/* 每路限制在 1000~2000 us。首次调试仍需卸载并确认实际机械限位。 */
static uint16_t LegPulse(uint8_t leg, float angle)
{
    if (angle < 45.0f) angle = 45.0f;
    if (angle > 135.0f) angle = 135.0f;
    if (leg == 1 || leg == 3) angle = 180.0f - angle;
    return (uint16_t)(angle * 2000.0f / 180.0f + 500.5f);
}

void Servo_SetAngle1(float angle) { PWM_SetCompare1(LegPulse(1, angle)); }
void Servo_SetAngle2(float angle) { PWM_SetCompare2(LegPulse(2, angle)); }
void Servo_SetAngle3(float angle) { PWM_SetCompare3(LegPulse(3, angle)); }
void Servo_SetAngle4(float angle) { PWM_SetCompare4(LegPulse(4, angle)); }
void Servo_SetAngle5(float angle) { PWM_SetCompare5(LegPulse(5, angle)); }

static uint16_t pose_start[5], pose_target[5];
static uint8_t pose_frame, pose_frames;

static void ReadPulses(uint16_t p[5])
{
    p[0] = (uint16_t)__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_3);
    p[1] = (uint16_t)__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_1);
    p[2] = (uint16_t)__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_4);
    p[3] = (uint16_t)__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_2);
    p[4] = (uint16_t)__HAL_TIM_GET_COMPARE(&htim2, TIM_CHANNEL_1);
}

static void WritePoseFrame(void)
{
    uint16_t pulse[5];
    /* 定点平滑插值 3t² - 2t³。每个阶段两端减速，所有腿共用同一时间轴。 */
    int32_t t = (int32_t)pose_frame * 1024 / pose_frames;
    int32_t weight = t * t * (3072 - 2 * t) / (1024 * 1024);
    for (uint8_t i = 0; i < 5; ++i) {
        int32_t delta = (int32_t)pose_target[i] - pose_start[i];
        pulse[i] = (uint16_t)(pose_start[i] + delta * weight / 1024);
    }

    /* 四腿共用 TIM1 预装载，避免更新事件落在四次写入中间。 */
    uint32_t held = htim1.Instance->CR1 & TIM_CR1_UDIS;
    SET_BIT(htim1.Instance->CR1, TIM_CR1_UDIS);
    PWM_SetCompare1(pulse[0]);
    PWM_SetCompare2(pulse[1]);
    PWM_SetCompare3(pulse[2]);
    PWM_SetCompare4(pulse[3]);
    __HAL_TIM_CLEAR_FLAG(&htim1, TIM_FLAG_UPDATE);
    if (!held) CLEAR_BIT(htim1.Instance->CR1, TIM_CR1_UDIS);
    PWM_SetCompare5(pulse[4]);
}

void Servo_StartTransition(const uint8_t angles[5], uint8_t frames)
{
    ReadPulses(pose_start);
    for (uint8_t i = 0; i < 5; ++i) {
        /* 上电尚未输出 PWM。首次从中位开始，不从 0 us 扫过。 */
        if (pose_start[i] < 1000 || pose_start[i] > 2000) pose_start[i] = 1500;
        pose_target[i] = LegPulse(i + 1, angles[i]);
    }
    pose_frames = frames ? frames : 1;
    pose_frame = 1;
    WritePoseFrame();
}

void Servo_StartPose(uint8_t a1, uint8_t a2, uint8_t a3, uint8_t a4)
{
    uint8_t angles[5] = {a1, a2, a3, a4, 90};
    Servo_StartTransition(angles, 25);
}

/* 每个 TIM1 更新事件只前进一步。最后一帧实际装载后才报告完成。 */
uint8_t Servo_UpdatePose(void)
{
    if (!__HAL_TIM_GET_FLAG(&htim1, TIM_FLAG_UPDATE)) return 0;
    if (pose_frame >= pose_frames) return 1;
    ++pose_frame;
    WritePoseFrame();
    return 0;
}

void Servo_DisablePulses(void)
{
    PWM_SetCompare1(0);
    PWM_SetCompare2(0);
    PWM_SetCompare3(0);
    PWM_SetCompare4(0);
    PWM_SetCompare5(0);
}

/* 反算的是目标角度，不能反馈实际轴位置。未输出脉冲时返回 0。 */
static uint8_t ReadAngle(uint8_t leg)
{
    uint16_t pulses[5];
    ReadPulses(pulses);
    uint16_t p = pulses[leg - 1];
    if (p < 500 || p > 2500) return 0;
    uint8_t angle = (uint8_t)(((p - 500) * 180 + 1000) / 2000);
    return (leg == 1 || leg == 3) ? 180 - angle : angle;
}

uint8_t Servo_GetAngle1(void) { return ReadAngle(1); }
uint8_t Servo_GetAngle2(void) { return ReadAngle(2); }
uint8_t Servo_GetAngle3(void) { return ReadAngle(3); }
uint8_t Servo_GetAngle4(void) { return ReadAngle(4); }
uint8_t Servo_GetAngle5(void) { return ReadAngle(5); }
