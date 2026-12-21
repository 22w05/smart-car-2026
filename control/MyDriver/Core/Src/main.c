/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdio.h"
#include "OLED.h"
#include "servo.h"
#include "Move.h"
#include <time.h>
#include <stdlib.h>
uint16_t OLED_Slow_Down = 0;  // TIM4 中断每毫秒累加，主循环准备刷新时清零。
char display_buf[32];
char buf[32];

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define CMD_NONE 0x100U  // 超出单字节范围，保留 0x00 作为停止命令

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static uint8_t rx_data[256];       // USART3 语音
static uint8_t bt_rx_data[32];     // USART2 蓝牙
static volatile uint16_t pending_cmd = CMD_NONE;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/**
 * 计数超过 100 才刷新一次。先清空显存，再按 Face_Mode 选择整屏位图，最后统一传输。
 * 即使表情未变化也会刷新，传输耗时会影响下一次运动轮询。
 */
void OLED_Proc(void){
	if(OLED_Slow_Down <= 100) return;
	OLED_Slow_Down = 0;
	
	/* 仅模式 0 至 6 会重绘。其他值没有对应分支，末尾仍会发送原有显存。 */
	switch(Face_Mode)
	{
		case 0:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_sleep);//睡觉
		break;
		
		case 1:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_stare);// 注视表情，部分动作结束后切回此图
		break;
		
		case 2:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_happy);// 开心表情，用于行走、转向和摇尾巴
		break;
		
		case 3:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_mania);// 激动表情，预留给模式 3
		break;
		
		case 4:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_very_happy);//非常快乐
		break;
		
		case 5:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_eyes);//眼睛
		break;
		
		case 6:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_hello);// 问候表情，预留给模式 6
		break;
	}
	OLED_Update();
}


/**
 * 只累计 TIM4 更新事件。按 72 MHz 定时器时钟计算，每 7200 × 10 个时钟触发一次，即 1 ms。
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){
    if(htim->Instance == htim4.Instance){  // 1毫秒定时器
		OLED_Slow_Down++;
	}
}

/* 普通模式 DMA 每次收到空闲事件或填满缓冲区后，都要重新启动接收。 */
static void CommandRx_Start(UART_HandleTypeDef *huart)
{
    HAL_StatusTypeDef status;
    if (huart->Instance == USART3) {
        status = HAL_UARTEx_ReceiveToIdle_DMA(huart, rx_data, sizeof(rx_data));
    } else if (huart->Instance == USART2) {
        status = HAL_UARTEx_ReceiveToIdle_DMA(huart, bt_rx_data, sizeof(bt_rx_data));
    } else {
        return;
    }

    if (status == HAL_OK) {
        __HAL_DMA_DISABLE_IT(huart->hdmarx, DMA_IT_HT);
    }
}

/* 两路串口只登记最新指令，避免中断在 Move_Process 执行到一半时改写动作状态。 */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance == USART3) {
        // 语音模块沿用原协议，只取本批数据的首字节。
        if (Size > 0) {
            pending_cmd = rx_data[0];
        }
    } else if (huart->Instance == USART2) {
        // HC-04 每个命令占一个字节。忽略回车换行，连发时保留最后一条。
        for (uint16_t i = 0; i < Size; i++) {
            uint8_t cmd = bt_rx_data[i];
            if (cmd != '\r' && cmd != '\n') {
                pending_cmd = cmd;
            }
        }
    }
    CommandRx_Start(huart);
}

/* 遇到溢出、帧错误等导致 HAL 终止接收时，恢复对应串口的 DMA。 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->RxState == HAL_UART_STATE_READY) {
        CommandRx_Start(huart);
    }
}

/* 蓝牙和语音共用动作表。0x10、0x11、0x12 分别对应十进制 16、17、18。 */
static void Command_Process(void)
{
    uint16_t cmd;
    uint32_t primask;
    if (pending_cmd == CMD_NONE) return;

    // 读取和清空之间不能被新指令打断。
    primask = __get_PRIMASK();
    __disable_irq();
    cmd = pending_cmd;
    pending_cmd = CMD_NONE;
    __set_PRIMASK(primask);

    // 第二个参数为动作轮数。行尾的 ASR 和 ASRTO 是原语音模块配置。
    switch (cmd) {
        case 0x01: Face_Mode=0;		Move_Start_Continuous(MOVE_SLEEP, 1); 				break;   //{ID:1,keyword:"命令词",ASR:		"睡觉",				ASRTO:"晚安，玛卡巴卡"}
        case 0x02: Face_Mode=1; 	Move_Start_Continuous(MOVE_DunXia, 1); 				break;   //{ID:2,keyword:"命令词",ASR:		"蹲下",				ASRTO:"知道了"}
        case 0x03: Face_Mode=5;	 	Move_Start_Continuous(MOVE_STAND, 1); 				break;   //{ID:3,keyword:"命令词",ASR:		"立正",				ASRTO:"我立了"}
        case 0x04: Face_Mode=1; 	Move_Start_Continuous(MOVE_PaXia, 1); 				break;   //{ID:4,keyword:"命令词",ASR:		"趴下",				ASRTO:"你搁这训狗呢"}
        case 0x05: Face_Mode=2; 	Move_Start_Continuous(MOVE_FORWARD, 2); 			break;   //{ID:5,keyword:"命令词",ASR:		"前进",				ASRTO:"我他妈创死你"}
        case 0x06: Face_Mode=2; 	Move_Start_Continuous(MOVE_BEHIND, 2); 				break;   //{ID:6,keyword:"命令词",ASR:		"后退",				ASRTO:"请注意倒车，坦克是没有后视镜的"}
        case 0x07: Face_Mode=2; 	Move_Start_Continuous(MOVE_LEFT, 5);			 	break;   //{ID:7,keyword:"命令词",ASR:		"左转",				ASRTO:"曼波左转"}
        case 0x08: Face_Mode=2; 	Move_Start_Continuous(MOVE_RIGHT, 5); 				break;   //{ID:8,keyword:"命令词",ASR:		"右转",				ASRTO:"曼波右转"}
        case 0x09: Face_Mode=2;	 	Move_Start_Continuous(MOVE_SHAKE_QIANHOU, 1); 		break;   //{ID:9,keyword:"命令词",ASR:		"摇摆",				ASRTO:"曼波傻笑"}
        case 0x10: Face_Mode=4; 	Move_Start_Continuous(MOVE_FAST_SHAKE_QIANHOU, 1); 	break;   //{ID:10,keyword:"命令词",ASR:		"加速",				ASRTO:"wow"}
        case 0x11: Face_Mode=4; 	Move_Start_Continuous(MOVE_FAST_SHAKE_QIANHOU, 1); 	break;   //{ID:11,keyword:"命令词",ASR:		"摇摆加速",			ASRTO:"欧耶"}
        case 0x12: Face_Mode=2;		Move_Start_Continuous(MOVE_WAG_TAIL, 1);			break;   //{ID:12,keyword:"命令词",ASR:		"摇尾巴",			ASRTO:"哈基米"}
        case 0x00:  // 停止
        default:   Move_Stop(); 														break;  // 未知命令只停止步进，PWM 仍保持原目标
    }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
/**
 * 先配置系统时钟和外设，再展示开机画面。等待 500 ms 和 3000 ms 期间尚未启动语音和蓝牙接收。
 * 开启 PWM 后登记睡觉动作，进入主循环才执行第一步。屏幕与运动共用主循环。
 */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_TIM4_Init();
  MX_USART3_UART_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  MX_TIM2_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  /* 先让显示模块供电稳定，再写入开机画面。此处的延时只发生在上电阶段。 */
  
	HAL_Delay(500);//等待屏幕供电稳定
		
	OLED_Init();  // OLED屏幕初始化
	
	OLED_Clear();
	OLED_ShowImage(0, 0, 64, 64, PDX);
	OLED_ShowImage(64, 0, 64, 64, Liu);
	OLED_Update();
	
	HAL_Delay(3000);  // 两幅 64 × 64 位图并排显示 3 秒，此时尚未启动舵机和串口接收。
	
	Servo_Init();// 初始化舵机
	Move_Init();
    Move_Start_Continuous(MOVE_SLEEP, 1);

	CommandRx_Start(&huart3);  // 语音模块
	CommandRx_Start(&huart2);  // HC-04 蓝牙模块
	
	HAL_TIM_Base_Start_IT(&htim4);  // 开启定时器4定时中断
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	  /* 屏幕传输和步态调度共用主循环，刷新期间定时器仍会输出上一组脉宽。 */
	  OLED_Proc();         // OLED显示处理
	  Command_Process();   // 执行最新的语音或蓝牙指令
	  Move_Process();      // 运动控制处理
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
