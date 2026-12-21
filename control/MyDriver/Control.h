#ifndef DOG_CONTROL_H
#define DOG_CONTROL_H

#include "Move.h"

#define PC_TIMEOUT_MS       500U
#define MANUAL_TIMEOUT_MS   800U
#define PC_FRAME_MS          50U
#define ACTION_CAPACITY       8U

/* 从低到高排序，两路 STOP 均绕过优先级和队列。 */
typedef enum { SOURCE_NONE, SOURCE_VOICE, SOURCE_PC } Source;
typedef enum {
    CTRL_IDLE, CTRL_ACTION, CTRL_SEARCH, CTRL_STOPPING, CTRL_STOPPED, CTRL_FAULT
} ControlState;
typedef enum {
    FAULT_NONE, FAULT_TIMEOUT, FAULT_FRAME, FAULT_UART, FAULT_OVERFLOW, FAULT_PWM
} ControlFault;

typedef struct {
    ControlState state;
    ControlFault fault;
    Source owner;
    uint8_t active;
    uint8_t queued;
    uint8_t face;
    uint32_t last_rx;
} ControlStatus;

extern ControlStatus g_control;
void Control_Init(void);
void Control_Process(void);
void Control_Report(void);
char *Control_Label(void);

#endif
