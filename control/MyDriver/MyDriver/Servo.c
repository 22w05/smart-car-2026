#include "servo.h"
#include "tim.h"

/**
 * 本文件按引脚和通道描述接线。腿部左右方向需要对照实物确认，原头文件与实现的左右标记相反。
 * 计数频率为 1 MHz，比较值等于高电平微秒数。以 90 度为例，脉宽为 1500 微秒，占周期的 7.5%。
 * 四腿按逻辑角度 0 至 180 度换算。插值起点取上一次指令的脉宽，无法测得实际轴位置。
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


/* 单腿步态和四腿姿态共用同一套方向和脉宽换算。 */
static uint16_t LegPulse(uint8_t leg, float angle)
{
    if (angle < 0.0f) angle = 0.0f;
    if (angle > 180.0f) angle = 180.0f;
    if (leg == 1 || leg == 3) angle = 180.0f - angle;
    return (uint16_t)(angle / 180.0f * 2000.0f + 500.0f);
}

void Servo_SetAngle1(float Angle) { PWM_SetCompare1(LegPulse(1, Angle)); }
void Servo_SetAngle2(float Angle) { PWM_SetCompare2(LegPulse(2, Angle)); }
void Servo_SetAngle3(float Angle) { PWM_SetCompare3(LegPulse(3, Angle)); }
void Servo_SetAngle4(float Angle) { PWM_SetCompare4(LegPulse(4, Angle)); }

/* TIM1 每 20 ms 更新一次。25 帧沿用原姿态动作的 500 ms 时间。 */
#define POSE_FRAMES 25
static uint16_t pose_start[4];
static uint16_t pose_target[4];
static uint8_t pose_frame;

static void WritePoseFrame(void)
{
    uint16_t pulse[4];
    for (uint8_t i = 0; i < 4; ++i) {
        int32_t delta = (int32_t)pose_target[i] - pose_start[i];
        pulse[i] = (uint16_t)(pose_start[i] + delta * pose_frame / POSE_FRAMES);
    }

    /* HAL 已为四路 CCR 打开预装载。短暂禁止更新，避免跨周期只装载部分通道。 */
    uint32_t held = htim1.Instance->CR1 & TIM_CR1_UDIS;
    SET_BIT(htim1.Instance->CR1, TIM_CR1_UDIS);
    PWM_SetCompare1(pulse[0]);
    PWM_SetCompare2(pulse[1]);
    PWM_SetCompare3(pulse[2]);
    PWM_SetCompare4(pulse[3]);
    __HAL_TIM_CLEAR_FLAG(&htim1, TIM_FLAG_UPDATE);
    if (!held) CLEAR_BIT(htim1.Instance->CR1, TIM_CR1_UDIS);
}

void Servo_StartPose(uint8_t a1, uint8_t a2, uint8_t a3, uint8_t a4)
{
    pose_start[0] = __HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_3);
    pose_start[1] = __HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_1);
    pose_start[2] = __HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_4);
    pose_start[3] = __HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_2);
    pose_target[0] = LegPulse(1, a1);
    pose_target[1] = LegPulse(2, a2);
    pose_target[2] = LegPulse(3, a3);
    pose_target[3] = LegPulse(4, a4);

    /* 上电时 CCR 为 0，沿用原程序直接给出开机姿态，避免从无效脉宽扫过。 */
    for (uint8_t i = 0; i < 4; ++i) {
        if (pose_start[i] < 500 || pose_start[i] > 2500) {
            pose_start[i] = pose_target[i];
        }
    }
    pose_frame = 1;
    WritePoseFrame();
}

/* 仅在主循环处理当前姿态时推进。最后一帧实际装载后才报告完成。 */
uint8_t Servo_UpdatePose(void)
{
    if (!__HAL_TIM_GET_FLAG(&htim1, TIM_FLAG_UPDATE)) return 0;
    if (pose_frame >= POSE_FRAMES) return 1;
    ++pose_frame;
    WritePoseFrame();
    return 0;
}

/**
 * 按正向安装换算。逻辑角度从 0 增至 180 度时，脉宽从 500 增至 2500 微秒，调用前需检查机械限位。
 */
void Servo_SetAngle5(float Angle)
{
	PWM_SetCompare5(Angle / 180 * 2000 + 500);
}


/**
 * 从 TIM1_CH2 反算目标角度，无法读取实际轴位置。注意写入使用 TIM1_CH3，两者通道不一致。此处也未还原反向角度。
 */
uint8_t Servo_GetAngle1(void)
{
	return (__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_2) - 500) * 180 / 2000;
}
/**
 * 从 TIM1_CH1 反算目标角度，无法读取实际轴位置。
 */
uint8_t Servo_GetAngle2(void)
{
	return (__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_1) - 500) * 180 / 2000;
}
/**
 * 从 TIM1_CH3 反算目标角度，无法读取实际轴位置。注意写入使用 TIM1_CH4，两者通道不一致。此处也未还原反向角度。
 */
uint8_t Servo_GetAngle3(void)
{
	return (__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_3) - 500) * 180 / 2000;
}
/**
 * 从 TIM1_CH4 反算目标角度，无法读取实际轴位置。注意写入使用 TIM1_CH2，两者通道不一致。
 */
uint8_t Servo_GetAngle4(void)
{
	return (__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_4) - 500) * 180 / 2000;
}
/**
 * 从 TIM2_CH1 反算目标角度，无法读取实际轴位置。
 */
uint8_t Servo_GetAngle5(void)
{
	return (__HAL_TIM_GET_COMPARE(&htim2, TIM_CHANNEL_1) - 500) * 180 / 2000;
}

