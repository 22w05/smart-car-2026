#include "Move.h"
#include "servo.h"

MoveControl_t g_move_ctrl;  // 全局运动控制结构体
int movedelay = 150;        // 前进、后退及转向的步间隔，单位为毫秒。摇摆和摇尾使用独立间隔。
uint8_t Face_Mode = 0;  // 显示模式索引，初值 0 对应睡觉表情

// ==================== 基础控制函数 ====================

/**
 * 上电时清空动作、计时基准与重复计数。这里只初始化软件状态，舵机要等首次执行姿态指令才收到目标脉宽。
 */
void Move_Init(void) {
    g_move_ctrl.current_state = MOVE_IDLE;
    g_move_ctrl.step = 0;
    g_move_ctrl.last_time = 0;
    g_move_ctrl.delay_ms = 0;
    g_move_ctrl.repeat_count = 0;
    g_move_ctrl.is_busy = 0;
    g_move_ctrl.target_repeats = 0;
    g_move_ctrl.completed_repeats = 0;
}

/**
 * 立即替换当前动作，未完成的轮次不排队。times 为 0 时持续循环，为正数时按完整轮次计数。
 * 注意此处只重置时间戳，未清零 delay_ms。先检查时间的动作会沿用上一动作的等待间隔。
 */
void Move_Start_Continuous(MoveState_t state, uint8_t times) {
    g_move_ctrl.current_state = state;
    g_move_ctrl.step = 0;
    g_move_ctrl.last_time = HAL_GetTick();
    g_move_ctrl.is_busy = (state != MOVE_IDLE);
    g_move_ctrl.repeat_count = 0;
    g_move_ctrl.target_repeats = times;
    g_move_ctrl.completed_repeats = 0;
}

/**
 * 停止推进步骤并清空轮次。定时器仍持续输出最后写入的脉宽，四腿和尾巴不会自动回中。
 */
void Move_Stop(void) {
    g_move_ctrl.current_state = MOVE_IDLE;
    g_move_ctrl.step = 0;
    g_move_ctrl.is_busy = 0;
    g_move_ctrl.target_repeats = 0;
    g_move_ctrl.completed_repeats = 0;
}

/**
 * 返回软件忙标志。没有位置反馈，因此空闲只表示程序已结束动作序列，不能证明舵机到位。
 */
uint8_t Move_IsBusy(void) {
    return g_move_ctrl.is_busy;
}
/**
 * 用无符号毫秒差计算经过时间，允许计数器跨越回绕点。未到期立即返回，到期才更新基准。
 * 若主循环被屏幕刷新拖慢，本次只推进一步，不补发错过的中间目标。
 */
static uint8_t Check_Delay(void) {
    if (HAL_GetTick() - g_move_ctrl.last_time >= g_move_ctrl.delay_ms) {
        g_move_ctrl.last_time = HAL_GetTick();
        return 1;
    }
    return 0;
}

/**
 * 每完成一轮调用一次。无限模式从第 0 步重新开始，有限模式先累计完成次数，再决定继续或停止。
 * 重新开始时保留上一步的延时和局部静态角度。
 */
static void Check_Repeat_And_Continue(void) {
    if (g_move_ctrl.target_repeats == 0) {// 连续模式:一直重复
        g_move_ctrl.step = 0;
        g_move_ctrl.repeat_count = 0;
    } else {// 指定次数模式
        g_move_ctrl.completed_repeats++;
        if (g_move_ctrl.completed_repeats < g_move_ctrl.target_repeats) {
            g_move_ctrl.step = 0;
            g_move_ctrl.repeat_count = 0;
        } else {
            Move_Stop();  // 达到指定次数,停止
        }
    }
}

// ==================== 动作处理函数 ====================
/*
 * 步态表中的角度均为逻辑角度，1、3 号的方向转换在 Servo.c 中完成。
 * 对角分组为 1 号前腿配 4 号后腿、3 号前腿配 2 号后腿。未写入的关节沿用上次目标。
 * step 只在一个阶段完成后推进。前进和后退的每步直接写目标，摇摆则多次进入同一个 case 逐步改变角度。
 * 末步先判断本轮结束后是否还有下一轮，再调用统一计数函数。判断时 completed_repeats 尚未加 1。
 * 当 target_repeats 为 0 时，末步的表情判断仍会成立，随后计数函数将动作送回第 0 步。
 */

/**
 * 第 0 步直接把四腿设为 90 度，不调整尾巴。第 1 步等待 500 ms 后结算轮次。
 */
static void Process_Stand(void) {
    switch (g_move_ctrl.step) {
        case 0:	Servo_SetAngle1(90);	Servo_SetAngle2(90);	Servo_SetAngle3(90);	Servo_SetAngle4(90);	g_move_ctrl.delay_ms = 500;g_move_ctrl.step++;	break;
        case 1:	if (Check_Delay())  	Check_Repeat_And_Continue();	break;
    }
}

/**
 * 第 0 至 3 步先驱动 2、3 号腿，再驱动 1、4 号腿，随后按相同顺序回中。
 * 第 4 至 7 步改为 1、4 号先到 45 度，2、3 号再到 135 度，随后依次回中。第 8 步尾巴回中，末轮恢复表情 1。
 */
static void Process_Forward(void) {
    if (!Check_Delay()) return;
    
    switch (g_move_ctrl.step) {
        case 0:	Servo_SetAngle2(45);        Servo_SetAngle3(45);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 1:	Servo_SetAngle1(135);       Servo_SetAngle4(135);       g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 2:	Servo_SetAngle2(90);        Servo_SetAngle3(90);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 3:	Servo_SetAngle1(90);        Servo_SetAngle4(90);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 4:	Servo_SetAngle1(45);        Servo_SetAngle4(45);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 5:	Servo_SetAngle2(135);       Servo_SetAngle3(135);       g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 6:	Servo_SetAngle1(90);        Servo_SetAngle4(90);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 7:	Servo_SetAngle2(90);        Servo_SetAngle3(90);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 8:	Servo_SetAngle5(90);	if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	Face_Mode=1;	Check_Repeat_And_Continue(); break;
    }
}

/**
 * 保持前进的分组顺序，将 45 度和 135 度互换。第 8 步结算轮次，不修改尾巴目标。
 */
static void Process_Behind(void) {
    if (!Check_Delay()) return;
    
    switch (g_move_ctrl.step) {
        case 0:	Servo_SetAngle2(135);        Servo_SetAngle3(135);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 1:	Servo_SetAngle1(45);         Servo_SetAngle4(45);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 2:	Servo_SetAngle2(90);         Servo_SetAngle3(90);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 3:	Servo_SetAngle1(90);         Servo_SetAngle4(90);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 4:	Servo_SetAngle1(135);        Servo_SetAngle4(135);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 5:	Servo_SetAngle2(45);         Servo_SetAngle3(45);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 6:	Servo_SetAngle1(90);         Servo_SetAngle4(90);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 7:	Servo_SetAngle2(90);         Servo_SetAngle3(90);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 8:	if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	Face_Mode=1;	Check_Repeat_And_Continue(); break;
    }
}

/**
 * 先让 1、4 号分别转至 45、135 度，再让 2、3 号执行同样的角度组合，最后按组依次回中。
 */
static void Process_Left(void) {
    if (!Check_Delay()) return;
	
    switch (g_move_ctrl.step) {
        case 0: Servo_SetAngle1(45); 	Servo_SetAngle4(135);	 g_move_ctrl.delay_ms = movedelay; g_move_ctrl.step++; break;
        case 1: Servo_SetAngle2(45); 	Servo_SetAngle3(135); 	 g_move_ctrl.delay_ms = movedelay; g_move_ctrl.step++; break;
        case 2: Servo_SetAngle1(90);	 Servo_SetAngle4(90);	 g_move_ctrl.delay_ms = movedelay; g_move_ctrl.step++; break;
        case 3: Servo_SetAngle2(90); 	Servo_SetAngle3(90);	 g_move_ctrl.delay_ms = movedelay; g_move_ctrl.step++; break;
        case 4: if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	Face_Mode=1;	Check_Repeat_And_Continue(); break;
    }
}

/**
 * 目标角度与左转相同，起步和回中都由 2、3 号先执行。两组相位顺序决定转向。
 */
static void Process_Right(void) {
    if (!Check_Delay()) return;
	
    switch (g_move_ctrl.step) {
        case 0: Servo_SetAngle2(45); 	Servo_SetAngle3(135); 	g_move_ctrl.delay_ms = movedelay; 	g_move_ctrl.step++; break;
        case 1: Servo_SetAngle1(45); 	Servo_SetAngle4(135); 	g_move_ctrl.delay_ms = movedelay; 	g_move_ctrl.step++; break;
        case 2: Servo_SetAngle2(90); 	Servo_SetAngle3(90); 	g_move_ctrl.delay_ms = movedelay; 	g_move_ctrl.step++; break;
        case 3: Servo_SetAngle1(90); 	Servo_SetAngle4(90); 	g_move_ctrl.delay_ms = movedelay;	g_move_ctrl.step++; break;
        case 4: if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	Face_Mode=1;	Check_Repeat_And_Continue(); break;
    }
}

/**
 * 上电默认姿态。1、2 号设为 20 度，3、4 号设为 160 度，保持 500 ms 后结束本轮。
 */
static void Process_Sleep(void) {
    if (!Check_Delay()) return;
    switch (g_move_ctrl.step) {
        case 0: Servo_SetAngle1(20); Servo_SetAngle2(20); Servo_SetAngle3(160); Servo_SetAngle4(160); g_move_ctrl.delay_ms = 500; g_move_ctrl.step++; break;
        case 1: Check_Repeat_And_Continue(); break;
    }
}

/**
 * 四腿统一设为逻辑角度 20 度。反向安装的关节由舵机层转换，动作层无需重复翻转。
 */
static void Process_PaXia(void){
	if (!Check_Delay()) return;
    switch (g_move_ctrl.step) {
        case 0: Servo_SetAngle1(20); Servo_SetAngle2(20); Servo_SetAngle3(20); Servo_SetAngle4(20); g_move_ctrl.delay_ms = 500; g_move_ctrl.step++; break;
        case 1: Check_Repeat_And_Continue(); break;
    }
}

/**
 * 偶数阶段向 150 度递增，奇数阶段向 30 度递减，每次 2 度，间隔 10 ms。
 * 最后一轮四腿回中。完整执行后静态变量仍为 30 度，再次进入时不会重新初始化为 90 度。
 */
static void Process_Shake_QianHou(void) {
    if (!Check_Delay()) return;

	static uint8_t Shake_angle = 90;
    switch (g_move_ctrl.step) {
        case 0:if (Shake_angle < 150) {Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;  		break;
        case 1:if (Shake_angle > 30) {Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;			break;
        case 2:if (Shake_angle < 150) {Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;  		break;
        case 3:if (Shake_angle > 30) {Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;			break;
        case 4:if (Shake_angle < 150) {Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;  		break;
        case 5:if (Shake_angle > 30) {Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;			break;
        case 6:	if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	
			{Face_Mode=1;Servo_SetAngle1(90);	Servo_SetAngle2(90);	Servo_SetAngle3(90);	Servo_SetAngle4(90);}Check_Repeat_And_Continue();	break;
    }
}

/**
 * 1、2 号保持中位，3、4 号设为 20 度。等待 500 ms 后完成一轮，尾巴保持原值。
 */
static void Process_DunXia(void) {
    if (!Check_Delay()) return;
    switch (g_move_ctrl.step) {
        case 0: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(20); Servo_SetAngle4(20); g_move_ctrl.delay_ms = 500; g_move_ctrl.step++; break;
        case 1: Check_Repeat_And_Continue(); break;
    }
}

/**
 * 每 5 ms 更新 2 度，完成三次往返后四腿回中，再等待 500 ms。
 * 回中只改变四路输出，静态角度仍为 30 度。更新间隔短于 20 ms 的 PWM 周期，多个软件目标可能只对应一次实际脉冲。
 */
static void Process_FAST_Shake_QianHou(void) {
    if (!Check_Delay()) return;

	static uint8_t FAST_Shake_angle = 90;
    switch (g_move_ctrl.step) {
        case 0:if (FAST_Shake_angle < 150) {FAST_Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;  		break;
        case 1:if (FAST_Shake_angle > 30) {FAST_Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;			break;
        case 2:if (FAST_Shake_angle < 150) {FAST_Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;  		break;
        case 3:if (FAST_Shake_angle > 30) {FAST_Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;			break;
        case 4:if (FAST_Shake_angle < 150) {FAST_Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;  		break;
        case 5:if (FAST_Shake_angle > 30) {FAST_Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;			break;
        case 6:	Servo_SetAngle1(90);	Servo_SetAngle2(90);	Servo_SetAngle3(90);	Servo_SetAngle4(90);	g_move_ctrl.delay_ms = 500;g_move_ctrl.step++;	break;
        case 7:	if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	Face_Mode=1;Check_Repeat_And_Continue();	break;
    }
}

/**
 * 前六个阶段让四腿保持中位，尾巴每 2 ms 改变 1 度，在 30 至 150 度之间往返。
 * 结束时尾巴回中，3、4 号腿改为 30 度。静态角度仍为 150 度，再次启动可能跳变。
 */
static void Process_Wag_Tail(void) {
    if (!Check_Delay()) return;
	
	static uint8_t Wag_Tail_angle = 90;
    switch (g_move_ctrl.step) {
        case 0: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle > 30) {Wag_Tail_angle--; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 1: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle < 150) {Wag_Tail_angle++; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 2: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle > 30) {Wag_Tail_angle--; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 3: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle < 150) {Wag_Tail_angle++; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 4: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle > 30) {Wag_Tail_angle--; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 5: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle < 150) {Wag_Tail_angle++; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 6: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(30); Servo_SetAngle4(30); Servo_SetAngle5(90); 
				if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))Face_Mode=1;	Check_Repeat_And_Continue(); break;
    }
}

// ==================== 主处理函数 ====================
/**
 * 主循环每次只分派当前动作，空闲时直接返回。串口回调也会写控制结构，若在步骤中途抢占，旧步骤可能继续修改新动作的步号。
 */
void Move_Process(void) {
    if (!g_move_ctrl.is_busy) return;
    
    switch (g_move_ctrl.current_state) {
        case MOVE_SLEEP:       	  		Process_Sleep();     			break;
		case MOVE_DunXia:		  		Process_DunXia();	  			break;
        case MOVE_STAND:          		Process_Stand();        		break;
        case MOVE_PaXia:          		Process_PaXia();        		break;
        case MOVE_FORWARD:        		Process_Forward();      		break;
        case MOVE_BEHIND:         		Process_Behind();       		break;
        case MOVE_LEFT:           		Process_Left();         		break;
        case MOVE_RIGHT:          		Process_Right();        		break;
        case MOVE_SHAKE_QIANHOU:  		Process_Shake_QianHou(); 		break;
		case MOVE_FAST_SHAKE_QIANHOU:	Process_FAST_Shake_QianHou();	break;
        case MOVE_WAG_TAIL:       		Process_Wag_Tail();    			break;
        default:                  		Move_Stop();            		break;
    }
}
