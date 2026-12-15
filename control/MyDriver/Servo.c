#include "servo.h"
#include "tim.h"

/**
 * 本文件按引脚和通道描述接线。腿部左右方向需要对照实物确认，原头文件与实现的左右标记相反。
 * 计数频率为 1 MHz，比较值等于高电平微秒数。以 90 度为例，脉宽为 1500 微秒，占周期的 7.5%。
 * 设置函数将浮点结果转换为无符号整数，没有执行限幅。启动后若比较值仍为零，角度反算公式不适用。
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


/**
 * 先用 180 减去输入角度以补偿反向安装。逻辑角度从 0 增至 180 度时，脉宽从 2500 降至 500 微秒，调用前需检查机械限位。
 */
void Servo_SetAngle1(float Angle)
{
	Angle = 180 - Angle;
	PWM_SetCompare1(Angle / 180 * 2000 + 500);
}
/**
 * 按正向安装换算。逻辑角度从 0 增至 180 度时，脉宽从 500 增至 2500 微秒，调用前需检查机械限位。
 */
void Servo_SetAngle2(float Angle)
{
	PWM_SetCompare2(Angle / 180 * 2000 + 500);
}
/**
 * 先用 180 减去输入角度以补偿反向安装。逻辑角度从 0 增至 180 度时，脉宽从 2500 降至 500 微秒，调用前需检查机械限位。
 */
void Servo_SetAngle3(float Angle)
{
	Angle = 180 - Angle;
	PWM_SetCompare3(Angle / 180 * 2000 + 500);
}
/**
 * 按正向安装换算。逻辑角度从 0 增至 180 度时，脉宽从 500 增至 2500 微秒，调用前需检查机械限位。
 */
void Servo_SetAngle4(float Angle)
{
	PWM_SetCompare4(Angle / 180 * 2000 + 500);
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

