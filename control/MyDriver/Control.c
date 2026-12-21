#include "Control.h"
#include "usart.h"

#define CMD_STOP    0x00U
#define CMD_KEEP    0x7DU
#define CMD_RESET   0x7EU
#define CMD_STATUS  0x7FU
#define RX_CAPACITY 16U

typedef struct {
    uint8_t cmd;
    MoveState_t action;
    uint8_t face;
    uint8_t stream;
} Mapping;

/* 原语音模块的命令词配置，保留供对照。 */
//{ID:1,keyword:"命令词",ASR:		"睡觉",				ASRTO:"晚安，玛卡巴卡"}
//{ID:2,keyword:"命令词",ASR:		"蹲下",				ASRTO:"知道了"}
//{ID:3,keyword:"命令词",ASR:		"立正",				ASRTO:"我立了"}
//{ID:4,keyword:"命令词",ASR:		"趴下",				ASRTO:"你搁这训狗呢"}
//{ID:5,keyword:"命令词",ASR:		"前进",				ASRTO:"我他妈创死你"}
//{ID:6,keyword:"命令词",ASR:		"后退",				ASRTO:"请注意倒车，坦克是没有后视镜的"}
//{ID:7,keyword:"命令词",ASR:		"左转",				ASRTO:"曼波左转"}
//{ID:8,keyword:"命令词",ASR:		"右转",				ASRTO:"曼波右转"}
//{ID:9,keyword:"命令词",ASR:		"摇摆",				ASRTO:"曼波傻笑"}
//{ID:10,keyword:"命令词",ASR:		"加速",				ASRTO:"wow"}
//{ID:11,keyword:"命令词",ASR:		"摇摆加速",			ASRTO:"欧耶"}
//{ID:12,keyword:"命令词",ASR:		"摇尾巴",			ASRTO:"哈基米"}
static const Mapping actions[] = {
    {0x01, MOVE_SLEEP,              0, 0},
    {0x02, MOVE_DunXia,             1, 0},
    {0x03, MOVE_STAND,              5, 0},
    {0x04, MOVE_PaXia,              1, 0},
    {0x05, MOVE_FORWARD,            2, 1},
    {0x06, MOVE_BEHIND,             2, 1},
    {0x07, MOVE_LEFT,               2, 1},
    {0x08, MOVE_RIGHT,              2, 1},
    {0x09, MOVE_SHAKE_QIANHOU,      2, 0},
    {0x10, MOVE_FAST_SHAKE_QIANHOU, 4, 0},
    {0x11, MOVE_FAST_SHAKE_QIANHOU, 4, 0},
    {0x12, MOVE_WAG_TAIL,           2, 0},
    {0x13, MOVE_SEARCH,             1, 1}
};

static const Mapping *Lookup(uint8_t cmd)
{
    for (uint8_t i = 0; i < sizeof(actions) / sizeof(actions[0]); ++i)
        if (actions[i].cmd == cmd) return &actions[i];
    return NULL;
}

typedef struct {
    uint32_t time;
    Source source;
    uint8_t cmd;
} Command;

typedef struct {
    Command items[RX_CAPACITY];
    uint8_t count;
    uint8_t stop, query;
    ControlFault fault;
} Inbox;

static volatile Inbox rx;
static volatile struct {
    uint32_t start;
    uint8_t length, cmd;
} pc;
#define DMA_RX_SIZE 16U
static uint8_t voice_data[DMA_RX_SIZE], uart2_data[DMA_RX_SIZE];
static volatile uint8_t retry_mask;
static uint32_t retry_time;

ControlStatus g_control;
static const Mapping *queue[ACTION_CAPACITY];
static uint8_t head;
static char *reported;

/* 所有 USART 和 DMA 接收中断使用相同的抢占优先级。中断只收包，不更新 PWM。 */
static void Receive(Source source, uint8_t cmd, uint32_t now)
{
    if (cmd == CMD_STOP) {
        rx.stop = 1;
    } else if (cmd == CMD_STATUS) {
        rx.query = 1;  /* 查询不改变控制权，也不能给旧的运动续期。 */
    } else if (cmd != CMD_RESET && cmd != CMD_KEEP && !Lookup(cmd)) {
        rx.fault = FAULT_FRAME;
    } else if (rx.count >= RX_CAPACITY) {
        rx.fault = FAULT_OVERFLOW;
    } else {
        Command event = {now, source, cmd};
        rx.items[rx.count++] = event;
    }
}

/* 电脑协议 A5 5A CMD (CMD XOR FF)。只接受完整帧，错误包不能给看门狗续期。 */
static void PcByte(uint8_t b, uint32_t now)
{
    if (pc.length && now - pc.start >= PC_FRAME_MS) {
        rx.fault = FAULT_FRAME;
        pc.length = 0;
    }
    switch (pc.length) {
    case 0:
        if (b == 0xA5) {
            pc.length = 1;
            pc.start = now;
        } else rx.fault = FAULT_FRAME;
        break;
    case 1:
        if (b == 0x5A) pc.length = 2;
        else {
            rx.fault = FAULT_FRAME;
            pc.length = (b == 0xA5);
            pc.start = now;
        }
        break;
    case 2:
        pc.cmd = b;
        pc.length = 3;
        break;
    default:
        if ((uint8_t)(b ^ pc.cmd) == 0xFF) Receive(SOURCE_PC, pc.cmd, now);
        else rx.fault = FAULT_FRAME;
        pc.length = 0;
        break;
    }
}

static void ArmRx(UART_HandleTypeDef *uart)
{
    HAL_StatusTypeDef result;
    uint8_t bit;
    if (uart == &huart3) {
        bit = 4;
        result = HAL_UARTEx_ReceiveToIdle_DMA(uart, voice_data, sizeof(voice_data));
    } else if (uart == &huart2) {
        bit = 2;
        result = HAL_UARTEx_ReceiveToIdle_DMA(uart, uart2_data, sizeof(uart2_data));
    } else return;
    if (result == HAL_OK) {
        __HAL_DMA_DISABLE_IT(uart->hdmarx, DMA_IT_HT);
        retry_mask &= (uint8_t)~bit;
    } else {
        retry_mask |= bit;
        rx.fault = FAULT_UART;
    }
}

/* 两个口均用 DMA 接收。视觉帧可能被空闲中断拆开，一次回调也可能包含多帧。 */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *uart, uint16_t size)
{
    if (uart != &huart2 && uart != &huart3) return;
    uint32_t now = HAL_GetTick();
    if (size > DMA_RX_SIZE || uart->ErrorCode != HAL_UART_ERROR_NONE) {
        if (uart == &huart2) pc.length = 0;
        rx.fault = FAULT_UART;
    } else if (uart == &huart3) {
        for (uint16_t i = 0; i < size; ++i) {
            uint8_t b = voice_data[i];
            if (b != '\r' && b != '\n') Receive(SOURCE_VOICE, b, now);
        }
    } else {
        for (uint16_t i = 0; i < size; ++i) PcByte(uart2_data[i], now);
    }
    ArmRx(uart);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
    rx.fault = FAULT_UART;
    if (uart == &huart2) pc.length = 0;
    if (uart->RxState == HAL_UART_STATE_READY) ArmRx(uart);
}

/* 只在启动接收失败后重试。正常收包不依赖主循环的轮询周期。 */
static void RetryRx(uint32_t now)
{
    if (!retry_mask || now - retry_time < 100U) return;
    retry_time = now;
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    if (retry_mask & 2) ArmRx(&huart2);
    if (retry_mask & 4) ArmRx(&huart3);
    __set_PRIMASK(mask);
}

static void ClearQueue(void)
{
    head = 0;
    g_control.queued = 0;
}

static void Halt(ControlFault fault)
{
    ClearQueue();
    g_control.active = CMD_STOP;
    g_control.owner = SOURCE_NONE;
    g_control.face = 1;
    if (fault != FAULT_NONE) g_control.fault = fault;
    Move_Stop();
    if (Move_IsBusy()) g_control.state = CTRL_STOPPING;
    else g_control.state = g_control.fault ? CTRL_FAULT : CTRL_STOPPED;
}

static uint8_t Expired(uint32_t now)
{
    uint32_t limit = g_control.owner == SOURCE_PC ? PC_TIMEOUT_MS : MANUAL_TIMEOUT_MS;
    /* 覆盖正在执行和排队的所有动作，防止拔线后继续执行长队列。 */
    return g_control.owner != SOURCE_NONE && now - g_control.last_rx >= limit;
}

/* 姿态和表演按 FIFO 执行。方向是实时目标，未执行的旧方向不能在以后重放。 */
static void Schedule(Command c)
{
    if (c.cmd == CMD_KEEP) {
        if (c.source == g_control.owner) g_control.last_rx = c.time;
        return;
    }
    if (c.cmd == CMD_RESET || c.source < g_control.owner) return;
    const Mapping *next = Lookup(c.cmd);
    if (!next) {
        Halt(FAULT_FRAME);
        return;
    }
    if (c.source > g_control.owner) {
        ClearQueue();
        g_control.owner = c.source;
    }
    g_control.last_rx = c.time;
    if (g_control.queued) {
        const Mapping *tail = queue[(head + g_control.queued - 1) % ACTION_CAPACITY];
        if (tail == next) return;
        if (tail->stream || c.source == SOURCE_PC) --g_control.queued;
    }

    const Mapping *running = Lookup(g_control.active);
    if (!g_control.queued && next == running) return;
    if (g_control.queued == ACTION_CAPACITY) {
        Halt(FAULT_OVERFLOW);
        return;
    }
    queue[(head + g_control.queued) % ACTION_CAPACITY] = next;
    ++g_control.queued;
}

static void Dispatch(void)
{
    if (!g_control.queued) {
        if (g_control.active >= 0x05) g_control.face = 1;
        g_control.active = CMD_STOP;
        g_control.owner = SOURCE_NONE;
        g_control.state = CTRL_IDLE;
        return;
    }
    const Mapping *next = queue[head];
    head = (head + 1) % ACTION_CAPACITY;
    --g_control.queued;
    g_control.active = next->cmd;
    g_control.face = next->face;
    g_control.state = next->action == MOVE_SEARCH ? CTRL_SEARCH : CTRL_ACTION;
    Move_Start_Continuous(next->action, next->stream ? 0 : 1);
}

void Control_Init(void)
{
    ControlStatus idle = {CTRL_IDLE, FAULT_NONE, SOURCE_NONE, 0, 0, 0, 0};
    g_control = idle;
    Move_Init();
    ClearQueue();
    rx.stop = rx.query = rx.count = retry_mask = pc.length = 0;
    reported = NULL;
    rx.fault = FAULT_NONE;
    retry_time = HAL_GetTick();
    ArmRx(&huart3);
    ArmRx(&huart2);
}

void Control_Process(void)
{
    Inbox batch;
    RetryRx(HAL_GetTick());
    /* 固定长度快照。STOP 和故障有独立标志，不占 FIFO 容量。 */
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    uint32_t now = HAL_GetTick();
    if (pc.length && now - pc.start >= PC_FRAME_MS) {
        pc.length = 0;
        rx.fault = FAULT_FRAME;
    }
    batch = rx;
    rx.stop = rx.query = rx.count = 0;
    rx.fault = FAULT_NONE;
    __set_PRIMASK(mask);

    if (batch.query) reported = NULL;
    if (batch.stop || batch.fault) {
        Halt(batch.fault);
    } else if (g_control.state >= CTRL_STOPPING) {
        /* 结束回中后才接受单独的复位。不能在同一批数据里解锁并启动。 */
        if (!Move_IsBusy() && !retry_mask && batch.count == 1 &&
            batch.items[0].cmd == CMD_RESET) {
            g_control.state = CTRL_IDLE;
            g_control.fault = FAULT_NONE;
        }
    } else {
        for (uint8_t i = 0; i < batch.count; ++i) {
            /* 超时后的首个包也不能唤醒旧动作。 */
            if (Expired(batch.items[i].time)) {
                Halt(FAULT_TIMEOUT);
                break;
            }
            Schedule(batch.items[i]);
            if (g_control.state >= CTRL_STOPPING) break;
        }
        if (Expired(now)) Halt(FAULT_TIMEOUT);
    }

    /* 若解析期间中断又收到了 STOP，本轮不再启动或推进普通动作。 */
    if ((rx.stop || rx.fault) && g_control.state < CTRL_STOPPING) return;
    if (!Move_Process(g_control.queued != 0)) {
        Halt(FAULT_PWM);
        return;
    }
    if (Move_IsBusy()) return;
    if (g_control.state == CTRL_STOPPING)
        g_control.state = g_control.fault ? CTRL_FAULT : CTRL_STOPPED;
    else if (g_control.state < CTRL_STOPPING && !rx.stop && !rx.fault)
        Dispatch();
}

char *Control_Label(void)
{
    switch (g_control.state) {
    case CTRL_STOPPING: return "STOPPING";
    case CTRL_STOPPED:  return "STOP  7E=RESET";
    case CTRL_SEARCH:   return "SEARCH";
    case CTRL_FAULT:
        switch (g_control.fault) {
        case FAULT_TIMEOUT:  return "TIMEOUT  7E=RESET";
        case FAULT_UART:     return "UART ERR  7E=RESET";
        case FAULT_FRAME:    return "BAD CMD  7E=RESET";
        case FAULT_OVERFLOW: return "QUEUE FULL  7E=RESET";
        default:             return "PWM ERR  7E=RESET";
        }
    case CTRL_ACTION:
        switch (g_control.active) {
        case 0x01: return "SLEEP";
        case 0x02: return "SQUAT";
        case 0x03: return "STAND";
        case 0x04: return "LIE";
        case 0x05: return "FORWARD";
        case 0x06: return "BACK";
        case 0x07: return "LEFT";
        case 0x08: return "RIGHT";
        case 0x09: return "SHAKE";
        case 0x12: return "WAG";
        default:   return "FAST SHAKE";
        }
    default: return "IDLE";
    }
}

/* 仅 USART2 返回状态，发送期间保留缓冲区。 */
void Control_Report(void)
{
    static uint8_t tx[24];
    char *text = Control_Label();
    if (reported == text || huart2.gState != HAL_UART_STATE_READY) return;
    uint16_t n = 0;
    while (text[n] && n < sizeof(tx) - 2) {
        tx[n] = (uint8_t)text[n];
        ++n;
    }
    tx[n++] = '\r';
    tx[n++] = '\n';
    if (HAL_UART_Transmit_IT(&huart2, tx, n) == HAL_OK) reported = text;
}
