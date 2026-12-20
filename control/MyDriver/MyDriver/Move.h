/* 枚举用于内部动作分派，不能直接将串口命令强转为枚举值。step 记录动作内部阶段，completed_repeats 只统计完整轮次。repeat_count 当前仅被清零。 */
#ifndef __MOVE_H
#define __MOVE_H

#include "main.h"

typedef enum {
    MOVE_IDLE = 0,          // 空闲时跳过动作分派，不关闭 PWM
    MOVE_SLEEP,           	// 1. 睡觉
	MOVE_DunXia,			// 2. 蹲下
    MOVE_STAND,             // 3. 立正
    MOVE_PaXia,             // 4. 趴下
    MOVE_FORWARD,           // 5. 前进
	MOVE_BEHIND,			// 6. 后退
    MOVE_LEFT,              // 7. 左转
    MOVE_RIGHT,             // 8. 右转
    MOVE_SHAKE_QIANHOU,     // 9. 摇摆
    MOVE_FAST_SHAKE_QIANHOU,// 10. 摇摆加速
    MOVE_WAG_TAIL,          // 11. 摇尾巴
} MoveState_t;

// 运动控制结构体
typedef struct {
    MoveState_t current_state;  // 当前动作状态
    uint8_t step;               // 下一次进入动作函数时选择的 case 编号
    uint32_t last_time;         // 启动动作或最近一次通过延时检查时的毫秒时间戳
    uint32_t delay_ms;          // 步态的等待时间，切换动作时清零，固定姿态使用 TIM1 帧计时
    uint8_t repeat_count;       // 预留的内部计数，当前只清零，不参与轮次判断
    uint8_t is_busy;            // 是否正在执行动作
    uint8_t target_repeats;     // 目标重复次数（0=连续，1=单次，>1=指定次数）
    uint8_t completed_repeats;  // 已完成重复次数
} MoveControl_t;

// 全局变量声明
extern MoveControl_t g_move_ctrl;
extern int movedelay;
extern uint8_t Face_Mode;

// 函数声明
void Move_Init(void);                                           // 初始化运动控制
void Move_Start_Continuous(MoveState_t state, uint8_t times);   // 启动动作（统一接口）
void Move_Stop(void);                                           // 停止当前动作
uint8_t Move_IsBusy(void);                                      // 检查是否正在执行动作
void Move_Process(void);                                        // 主处理函数（在主循环中调用）

#endif /* __MOVE_H */
