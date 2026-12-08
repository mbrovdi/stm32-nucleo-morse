/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * Blink + button project for NUCLEO-F411RE
  * - Green LED LD2 (PA5) blinks
  * - Blue button B1 (PC13) cycles the speed: slow -> medium -> fast
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>    // for snprintf (building text with numbers into strings)
#include <string.h>   // for strcmp, strncmp and strlen
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MORSE_UNIT_MS    200   // length of one Morse "unit" (a dot) in ms
#define MORSE_MAX_STEPS  400   // max LED on/off steps in one message
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* ---------- Sending text to the PC ---------- */
static void send(const char *text)
{
  HAL_UART_Transmit(&huart2, (uint8_t*)text, strlen(text), 100);
}

/* ---------- Morse code tables ---------- */
// Morse patterns for the letters A-Z
static const char *morseLetters[26] = {
  ".-",   "-...", "-.-.", "-..",  ".",    "..-.", "--.",  "....", "..",
  ".---", "-.-",  ".-..", "--",   "-.",   "---",  ".--.", "--.-", ".-.",
  "...",  "-",    "..-",  "...-", ".--",  "-..-", "-.--", "--.."
};
// Morse patterns for the digits 0-9
static const char *morseDigits[10] = {
  "-----", ".----", "..---", "...--", "....-",
  ".....", "-....", "--...", "---..", "----."
};

/* ---------- Morse "timeline" ----------
 * A message is turned into a list of steps: LED on or off for a number of units.
 * Morse timing rules (1 unit = MORSE_UNIT_MS):
 *   dot = 1 unit on, dash = 3 units on
 *   gap inside a letter = 1 unit, between letters = 3 units, between words = 7 units
 */
typedef struct {
  uint8_t ledOn;   // 1 = LED on, 0 = LED off
  uint8_t units;   // how long, in Morse units
} MorseStep;

static MorseStep morseSteps[MORSE_MAX_STEPS];
static uint16_t  morseStepCount = 0;   // how many steps in the current message
static uint16_t  morseStepIndex = 0;   // which step is playing now
static uint32_t  morseStepStart = 0;   // when the current step started (ms)
static uint8_t   morsePlaying   = 0;   // 1 while a message is being flashed

// Find the Morse pattern for one character (NULL if we don't know it)
static const char *morseFor(char c)
{
  if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';          // lower case -> upper case
  if (c >= 'A' && c <= 'Z') return morseLetters[c - 'A'];
  if (c >= '0' && c <= '9') return morseDigits[c - '0'];
  return NULL;
}

// Add one step to the timeline
static void morseAddStep(uint8_t ledOn, uint8_t units)
{
  if (morseStepCount < MORSE_MAX_STEPS)
  {
    morseSteps[morseStepCount].ledOn = ledOn;
    morseSteps[morseStepCount].units = units;
    morseStepCount++;
  }
}

// Switch LD2 on or off
static void ledSet(uint8_t on)
{
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

// Turn a text into LED steps, print the Morse to the PC and start flashing
static void morseStart(const char *text)
{
  uint8_t pendingGap = 0;   // LED-off gap to insert before the next dot/dash
  morseStepCount = 0;

  send("Morse: ");
  for (const char *p = text; *p != '\0'; p++)
  {
    if (*p == ' ')                       // space = gap between words
    {
      if (morseStepCount > 0 && pendingGap != 7)   // ignore extra/leading spaces
      {
        pendingGap = 7;
        send("/ ");
      }
      continue;
    }

    const char *code = morseFor(*p);
    if (code == NULL) continue;          // skip characters we don't know

    for (const char *s = code; *s != '\0'; s++)
    {
      if (pendingGap > 0) morseAddStep(0, pendingGap);   // LED off: the gap
      morseAddStep(1, (*s == '.') ? 1 : 3);              // LED on: dot or dash
      pendingGap = 1;                                    // next gap: inside a letter
    }
    pendingGap = 3;                      // next gap: between letters
    send(code);
    send(" ");
  }
  send("\r\n");

  if (morseStepCount == 0)
  {
    send("Nothing to send (use letters A-Z and digits 0-9).\r\n");
    return;
  }

  // start playing the first step
  morseStepIndex = 0;
  morseStepStart = HAL_GetTick();
  morsePlaying   = 1;
  ledSet(morseSteps[0].ledOn);
}

// Called again and again from the main loop: moves to the next step when it's time
static void morseUpdate(void)
{
  if (!morsePlaying) return;

  uint32_t stepLength = (uint32_t)morseSteps[morseStepIndex].units * MORSE_UNIT_MS;
  if (HAL_GetTick() - morseStepStart >= stepLength)
  {
    morseStepIndex++;
    if (morseStepIndex >= morseStepCount)   // message finished
    {
      morsePlaying = 0;
      ledSet(0);
      send("Done.\r\n");
      return;
    }
    ledSet(morseSteps[morseStepIndex].ledOn);
    morseStepStart = HAL_GetTick();
  }
}

// Stop a message in the middle
static void morseStop(void)
{
  morsePlaying = 0;
  ledSet(0);
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  uint32_t delays[] = {2000, 200, 50};      // blink speeds in ms: slow, medium, fast
  uint8_t mode = 0;                         // which speed we're using (0, 1 or 2)
  uint32_t lastToggle = 0;                  // when the LED last changed
  GPIO_PinState lastButton = GPIO_PIN_SET;  // button state last time (SET = not pressed)
  const char *names[] = {"slow", "medium", "fast"};
  char cmd[64];                             // the command being typed
  uint8_t cmdLen = 0;                       // how many characters so far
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
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  // Turn on the internal pull-up for the button pin (PC13),
  // so the pin reads a steady "not pressed" when nothing is connected
  GPIO_InitTypeDef buttonConfig = {0};
  buttonConfig.Pin  = B1_Pin;
  buttonConfig.Mode = GPIO_MODE_INPUT;
  buttonConfig.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(B1_GPIO_Port, &buttonConfig);

  send("Hello from STM32! Type help for commands.\r\n");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    // --- check the button (wire from PC13 to GND) ---
    GPIO_PinState button = HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin);
    if (button == GPIO_PIN_RESET && lastButton == GPIO_PIN_SET)  // just pressed
    {
      mode = (mode + 1) % 3;   // next speed
      HAL_Delay(20);           // debounce

      char msg[40];
      snprintf(msg, sizeof(msg), "Speed: %s (%lu ms)\r\n", names[mode], delays[mode]);
      send(msg);
    }
    lastButton = button;

    // --- LED: Morse message has priority, otherwise normal blinking ---
    if (morsePlaying)
    {
      morseUpdate();
    }
    else if (HAL_GetTick() - lastToggle >= delays[mode])
    {
      HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
      lastToggle = HAL_GetTick();
    }

    // --- receive commands from the PC ---
    uint8_t ch;
    if (HAL_UART_Receive(&huart2, &ch, 1, 0) == HAL_OK)   // a character arrived?
    {
      if (ch == '\r' || ch == '\n')        // Enter = command finished
      {
        if (cmdLen > 0)
        {
          cmd[cmdLen] = '\0';              // end the text
          cmdLen = 0;                      // ready for the next command
          char msg[80];
          uint8_t showSpeed = 0;

          if (strncmp(cmd, "morse ", 6) == 0)          // e.g. "morse SOS"
          {
            morseStart(cmd + 6);                       // the text after "morse "
          }
          else if (strcmp(cmd, "stop") == 0)
          {
            morseStop();
            send("Stopped.\r\n");
          }
          else if (strcmp(cmd, "slow") == 0)   { mode = 0; showSpeed = 1; }
          else if (strcmp(cmd, "medium") == 0) { mode = 1; showSpeed = 1; }
          else if (strcmp(cmd, "fast") == 0)   { mode = 2; showSpeed = 1; }
          else if (strcmp(cmd, "help") == 0)
          {
            send("Commands:\r\n");
            send("  morse <text>  flash text in Morse code, e.g. morse SOS\r\n");
            send("  stop          stop the Morse message\r\n");
            send("  slow / medium / fast   blink speed\r\n");
            send("  help          show this list\r\n");
          }
          else
          {
            snprintf(msg, sizeof(msg), "Unknown command: %s (type help)\r\n", cmd);
            send(msg);
          }

          if (showSpeed)
          {
            snprintf(msg, sizeof(msg), "Speed: %s (%lu ms)\r\n", names[mode], delays[mode]);
            send(msg);
          }
        }
      }
      else if (cmdLen < sizeof(cmd) - 1)   // normal character: store it
      {
        cmd[cmdLen++] = ch;
      }
    }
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

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 4;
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

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LD2_Pin */
  GPIO_InitStruct.Pin = LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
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
