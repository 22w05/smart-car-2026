#include "Move.h"
#include "Servo.h"

/* 逻辑顺序为腿 1、2、3、4 和尾巴。方向沿用原工程，角度统一限制在 45~135 度。 */
typedef uint8_t Pose[5];
static const Pose neutral = {90,90,90,90,90};
static const Pose poses[] = {
    {45,45,135,135,90}, {90,90,45,45,90}, {90,90,90,90,90}, {45,45,45,45,90}
};
static const Pose forward[] = {
    {90,45,45,90,90},  {135,45,45,135,90}, {135,90,90,135,90}, {90,90,90,90,90},
    {45,90,90,45,90},  {45,135,135,45,90}, {90,135,135,90,90}, {90,90,90,90,90}
};
static const Pose left[] = {
    {45,90,90,135,90}, {45,45,135,135,90}, {90,45,135,90,90}, {90,90,90,90,90}
};
static const Pose search[] = {
    {68,90,90,112,90}, {68,68,112,112,90}, {90,68,112,90,90}, {90,90,90,90,90}
};
static const Pose shake[] = {{130,130,130,130,90}, {50,50,50,50,90}};
static const Pose wag[] = {{90,90,90,90,50}, {90,90,90,90,130}};

MoveControl_t g_move_ctrl;
static uint8_t cycle_length;
static uint8_t at_neutral;

void Move_Init(void)
{
    MoveControl_t idle = {MOVE_IDLE, 0, 0, 0, 0, 0, 0};
    g_move_ctrl = idle;
    at_neutral = 0;
}

uint8_t Move_IsBusy(void)
{
    return g_move_ctrl.current_state != MOVE_IDLE;
}

static void BeginPhase(const Pose target, uint8_t frames)
{
    g_move_ctrl.phase_start = HAL_GetTick();
    g_move_ctrl.phase_frames = frames;
    Servo_StartTransition(target, frames);
}

static void BeginStep(void)
{
    uint8_t step = g_move_ctrl.step;
    MoveState_t action = g_move_ctrl.current_state;
    Pose reverse;
    switch (action) {
    case MOVE_SLEEP:
    case MOVE_DunXia:
    case MOVE_STAND:
    case MOVE_PaXia:
        cycle_length = 1;
        /* 单次姿态约 480 ms，预留一帧余量，在电脑看门狗到期前完成。 */
        BeginPhase(poses[action - MOVE_SLEEP], 24);
        break;
    case MOVE_FORWARD:
    case MOVE_BEHIND:
        cycle_length = 8;
        if (action == MOVE_FORWARD) {
            BeginPhase(forward[step], 8);
        } else {
            for (uint8_t i = 0; i < 5; ++i) reverse[i] = 180 - forward[step][i];
            BeginPhase(reverse, 8);
        }
        break;
    case MOVE_LEFT:
    case MOVE_RIGHT:
    case MOVE_SEARCH:
        cycle_length = 4;
        if (action == MOVE_SEARCH) {
            BeginPhase(search[step], 11);
        } else {
            /* 右转时对调两组对角腿的先后顺序，最后一步同样回中。 */
            if (action == MOVE_RIGHT && step < 3) step = 2 - step;
            BeginPhase(left[step], 8);
        }
        break;
    case MOVE_SHAKE_QIANHOU:
    case MOVE_FAST_SHAKE_QIANHOU:
    case MOVE_WAG_TAIL:
        cycle_length = 7;
        if (step == 6) BeginPhase(neutral, 10);
        else if (action == MOVE_WAG_TAIL) BeginPhase(wag[step % 2], 12);
        else BeginPhase(shake[step % 2], action == MOVE_SHAKE_QIANHOU ? 20 : 10);
        break;
    case MOVE_STOPPING:
        cycle_length = 1;
        BeginPhase(neutral, 10);
        break;
    default:
        g_move_ctrl.current_state = MOVE_IDLE;
        break;
    }
}

void Move_Start_Continuous(MoveState_t state, uint8_t times)
{
    g_move_ctrl.current_state = state;
    g_move_ctrl.step = 0;
    g_move_ctrl.completed_repeats = 0;
    g_move_ctrl.target_repeats = times;
    /* 从静态姿态切入步态前先回中。首次使能也给舵机留出对中时间。 */
    g_move_ctrl.preparing = (!at_neutral && state >= MOVE_FORWARD && state < MOVE_STOPPING);
    if (g_move_ctrl.preparing) BeginPhase(neutral, 15);
    else BeginStep();
}

void Move_Stop(void)
{
    /* 不等整轮结束，也不因重复 STOP 而从第一帧重新开始。待机时保持原输出。 */
    if (Move_IsBusy() && g_move_ctrl.current_state != MOVE_STOPPING)
        Move_Start_Continuous(MOVE_STOPPING, 1);
}

uint8_t Move_Process(uint8_t change_requested)
{
    MoveState_t state = g_move_ctrl.current_state;
    if (state == MOVE_IDLE) return 1;
    if (HAL_GetTick() - g_move_ctrl.phase_start > 20U * g_move_ctrl.phase_frames + 150U) {
        Servo_DisablePulses();
        Move_Init();
        return 0;
    }
    if (!Servo_UpdatePose()) return 1;

    if (g_move_ctrl.preparing) {
        g_move_ctrl.preparing = 0;
        at_neutral = 1;
    } else {
        ++g_move_ctrl.step;
        uint8_t complete = (g_move_ctrl.step == cycle_length);
        uint8_t half_walk = (state == MOVE_FORWARD || state == MOVE_BEHIND) && g_move_ctrl.step == 4;
        at_neutral = (state == MOVE_STAND || half_walk || (state >= MOVE_FORWARD && complete));
        if (complete) {
            g_move_ctrl.step = 0;
            ++g_move_ctrl.completed_repeats;
            if (g_move_ctrl.target_repeats &&
                g_move_ctrl.completed_repeats >= g_move_ctrl.target_repeats) {
                g_move_ctrl.current_state = MOVE_IDLE;
                return 1;
            }
        }
    }
    if (change_requested && at_neutral) g_move_ctrl.current_state = MOVE_IDLE;
    else BeginStep();
    return 1;
}
