#ifndef DOG_MOVE_H
#define DOG_MOVE_H

#include "main.h"

typedef enum {
    MOVE_IDLE = 0,
    MOVE_SLEEP, MOVE_DunXia, MOVE_STAND, MOVE_PaXia,
    MOVE_FORWARD, MOVE_BEHIND, MOVE_LEFT, MOVE_RIGHT,
    MOVE_SHAKE_QIANHOU, MOVE_FAST_SHAKE_QIANHOU, MOVE_WAG_TAIL,
    MOVE_SEARCH, MOVE_STOPPING
} MoveState_t;

typedef struct {
    MoveState_t current_state;
    uint8_t step;                 /* 正在插值的阶段，从 0 开始 */
    uint8_t target_repeats;       /* 0 表示连续 */
    uint32_t completed_repeats;
    uint32_t phase_start;
    uint8_t phase_frames;
    uint8_t preparing;
} MoveControl_t;

extern MoveControl_t g_move_ctrl;
void Move_Init(void);
void Move_Start_Continuous(MoveState_t state, uint8_t times);
void Move_Stop(void);
uint8_t Move_IsBusy(void);
/* 请求普通切换时，在最近的回中阶段交接。返回 0 表示 PWM 进度异常。 */
uint8_t Move_Process(uint8_t change_requested);

#endif
