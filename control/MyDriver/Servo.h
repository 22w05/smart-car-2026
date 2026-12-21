/**
 * 1、3 号为前腿，2、4 号为后腿。原头文件和实现文件的左右标记相反，因此以下按实际写入的引脚标识。
 * 设置函数接收逻辑角度，单位为度。读取函数只换算比较寄存器，不能反馈机械位置。
 */
#ifndef __SERVO_H
#define __SERVO_H
#include "main.h"  

void Servo_Init(void);//舵机初始化
void Servo_StartTransition(const uint8_t angles[5], uint8_t frames);
void Servo_DisablePulses(void);
void Servo_StartPose(uint8_t a1, uint8_t a2, uint8_t a3, uint8_t a4);  // 按腿编号给出逻辑角度
uint8_t Servo_UpdatePose(void);  // 主循环轮询，返回 1 表示最后一帧已装载
void Servo_SetAngle1(float Angle);  // 前腿，PA10，TIM1_CH3，反向换算
void Servo_SetAngle2(float Angle);  // 后腿，PA8，TIM1_CH1，正向换算
void Servo_SetAngle3(float Angle);  // 前腿，PA11，TIM1_CH4，反向换算
void Servo_SetAngle4(float Angle);  // 后腿，PA9，TIM1_CH2，正向换算
void Servo_SetAngle5(float Angle);  // 尾巴，PA15，TIM2_CH1，正向换算
uint8_t Servo_GetAngle1(void);  // 以下五个返回值均为整数，脉宽反算会四舍五入。
uint8_t Servo_GetAngle2(void);
uint8_t Servo_GetAngle3(void);
uint8_t Servo_GetAngle4(void);
uint8_t Servo_GetAngle5(void);

#endif
