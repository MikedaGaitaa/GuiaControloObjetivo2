/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "memorymap.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "funcaoLexica.h"
#include "funcaoSintatica.h"
#include <math.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

#ifndef HSEM_ID_0
#define HSEM_ID_0 (0U) /* HW semaphore 0*/
#endif

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#define MAX_TOKENS 4
#define MAX_CMD_SIZE 100


char rx_buffer[MAX_CMD_SIZE];
volatile uint16_t rx_length = 0;

volatile uint8_t comando_pronto = 0;
volatile uint8_t tx_pronto = 1;

extern estado_sistema_t estado_atual;
extern uint8_t motor_enabled;

// Variáveis do Encoder (Modificadas em ISR_P e ISR_T)
volatile int32_t inc_pos = 0;
volatile int32_t inc_speed = 0;

// Variáveis Físicas Calculadas (Modificadas na ISR_T, Lidas no main)
volatile float pos_rad = 0.0f;
volatile float pos_graus = 0.0f;
volatile float vel_rads = 0.0f;
volatile float vel_rpm = 0.0f;

// Variáveis de Controlo (comando R)
extern volatile uint8_t flag_nova_amostra;
extern volatile uint16_t periodo_amostragem;

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */
/* USER CODE BEGIN Boot_Mode_Sequence_0 */
  int32_t timeout;
/* USER CODE END Boot_Mode_Sequence_0 */

/* USER CODE BEGIN Boot_Mode_Sequence_1 */
  /* Wait until CPU2 boots and enters in stop mode or timeout*/
  timeout = 0xFFFF;
  while((__HAL_RCC_GET_FLAG(RCC_FLAG_D2CKRDY) != RESET) && (timeout-- > 0));
  if ( timeout < 0 )
  {
  Error_Handler();
  }
/* USER CODE END Boot_Mode_Sequence_1 */
  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();
/* USER CODE BEGIN Boot_Mode_Sequence_2 */
/* When system initialization is finished, Cortex-M7 will release Cortex-M4 by means of
HSEM notification */
/*HW semaphore Clock enable*/
__HAL_RCC_HSEM_CLK_ENABLE();
/*Take HSEM */
HAL_HSEM_FastTake(HSEM_ID_0);
/*Release HSEM in order to notify the CPU2(CM4)*/
HAL_HSEM_Release(HSEM_ID_0,0);
/* wait until CPU2 wakes up from stop mode */
timeout = 0xFFFF;
while((__HAL_RCC_GET_FLAG(RCC_FLAG_D2CKRDY) == RESET) && (timeout-- > 0));
if ( timeout < 0 )
{
Error_Handler();
}
/* USER CODE END Boot_Mode_Sequence_2 */

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART3_UART_Init();
  MX_TIM6_Init();
  /* USER CODE BEGIN 2 */
  HAL_UARTEx_ReceiveToIdle_IT(&huart3, (uint8_t*)rx_buffer, MAX_CMD_SIZE);
  // Prompt inicial
  uint8_t msg_inicial[] = "\r\nDigite o comando:\r\n ";
  HAL_UART_Transmit(&huart3, msg_inicial, sizeof(msg_inicial)-1, 100);
  uint32_t tempo_anterior_led = 0;

  //Inicializar o ESTADO_RESET
  MudarEstado(ESTADO_RESET);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
    {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

        // Pisca o LED
        if ((HAL_GetTick() - tempo_anterior_led) >= 200) {
           tempo_anterior_led = HAL_GetTick();
           HAL_GPIO_TogglePin(LED_BLINK_GPIO_Port, LED_BLINK_Pin);
        }

        // Se a Callback avisou que o utilizador terminou de enviar o comando
        if (comando_pronto) {
            comando_pronto = 0; // Baixa a flag imediatamente

            // 1. Fecha a string usando o tamanho exato registado pela Callback
            rx_buffer[rx_length] = '\0';

            char* tokens[MAX_TOKENS];
            int n_tokens = AnaliseLexica(rx_buffer, tokens, MAX_TOKENS, " \r\n");

            if (n_tokens > 0) {
                sintaxe_erro_t resultado = AnaliseSintatica(tokens, n_tokens);
                char msg[100];
                switch (resultado) {
                    case SINTAXE_OK:
                        sprintf(msg, "\r\n[OK] Comando '%s' aceite.\r\n", tokens[0]);
                        break;

                    case ERRO_CMD_DESCONHECIDO:
                        sprintf(msg, "\r\n[ERRO] O comando '%s' nao existe. Digite '?' para ajuda.\r\n", tokens[0]);
                        break;

                    case ERRO_NUM_ARGS:
                        sprintf(msg, "\r\n[ERRO] Numero incorreto de parametros para o comando '%s'.\r\n", tokens[0]);
                        break;

                    case ERRO_ARG_FORMATO:
                        sprintf(msg, "\r\n[ERRO] Formato invalido. Verifique se usou letras em vez de numeros.\r\n");
                        break;

                    case ERRO_ARG_LIMITES:
                        sprintf(msg, "\r\n[ERRO] Valor fora dos limites permitidos pelo sistema.\r\n");
                        break;

                    case ERRO_ESTADO_PROIBIDO:
                        sprintf(msg, "\r\n[ERRO] O comando '%s' nao e permitido no Estado %d.\r\n", tokens[0], estado_atual);
                        break;

                    case ERRO_TRANSICAO_FSM:
                        sprintf(msg, "\r\n[ERRO SEGURANCA] Transicao para o estado pedido foi bloqueada.\r\n");
                        break;

                    default:
                        sprintf(msg, "\r\n[ERRO] Falha critica no interpretador.\r\n");
                        break;
                }

                while (tx_pronto == 0);
                tx_pronto = 0;
                HAL_UART_Transmit_IT(&huart3, (uint8_t*)msg, strlen(msg));
            }

            // 2. FUNDAMENTAL: Volta a armar o recetor à escuta do próximo comando
            HAL_UARTEx_ReceiveToIdle_IT(&huart3, (uint8_t*)rx_buffer, MAX_CMD_SIZE);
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

  /** Supply configuration update enable
  */
  HAL_PWREx_ConfigSupply(PWR_DIRECT_SMPS_SUPPLY);

  /** Configure the main internal regulator output voltage
  */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  while(!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_DIV1;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2
                              |RCC_CLOCKTYPE_D3PCLK1|RCC_CLOCKTYPE_D1PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV1;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/*
 * CALLBACK DA ISR_T (Executa a cada H milissegundos definidos pelo TIM6)
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    // Verifica se quem chamou a interrupção foi mesmo o Timer 6
    if (htim->Instance == TIM6)
    {
        // 1. Captura segura e limpeza imediata da velocidade (Passo crítico)
        int32_t pulsos_neste_ciclo = inc_speed;
        inc_speed = 0; // Reset para a próxima janela de tempo

        // Captura da posição atual
        int32_t pulsos_totais = inc_pos;

        // 2. Cálculos Físicos
        // Conversão do tempo de amostragem de ms para segundos
        float dt = periodo_amostragem / 1000.0f;

        // --- CÁLCULO DA POSIÇÃO ---
        // 1920 pulsos = 2*PI radianos = 360 graus [cite: 365]
        pos_rad = (float)pulsos_totais * ((2.0f * M_PI) / 1920.0f);
        pos_graus = (float)pulsos_totais * (360.0f / 1920.0f);

        // --- CÁLCULO DA VELOCIDADE ---
        // Taxa de pulsos por segundo = pulsos_neste_ciclo / dt
        float taxa_pulsos = (float)pulsos_neste_ciclo / dt;

        // rad/s e RPM
        vel_rads = taxa_pulsos * ((2.0f * M_PI) / 1920.0f);
        vel_rpm = taxa_pulsos * (60.0f / 1920.0f);

        // 3. Levantar a bandeira para o comando 'R' no ciclo principal imprimir
        flag_nova_amostra = 1;
    }
}

/*
 * CALLBACK DA ISR_P (Executa sempre que o Canal A sobe de 0 para 1)
 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    // Verifica se a interrupção veio mesmo do pino do Canal A do encoder
    // Substitui 'CANAL_A_Pin' e 'CANAL_B_GPIO_Port' pelos nomes do teu CubeIDE
    if (GPIO_Pin == CANAL_A_Pin)
    {
        // 1. Lê o estado atual do Canal B para saber o sentido
        GPIO_PinState estado_B = HAL_GPIO_ReadPin(CANAL_B_GPIO_Port, CANAL_B_Pin);

        // 2. Lógica de Quadratura
        if (estado_B == GPIO_PIN_RESET) { // Sentido Horário (B está a 0) [cite: 381]
            inc_pos++;
            inc_speed++;
        } else {                          // Sentido Anti-horário (B está a 1) [cite: 381]
            inc_pos--;
            inc_speed--;
        }

        // 3. Mecanismo de Proteção (Limite de 10 voltas) [cite: 389]
        // 1 volta = 1920 pulsos. 10 voltas = 19200 pulsos. [cite: 365]
        if (inc_pos > 19200 || inc_pos < -19200)
        {
            inc_pos = 0; // Reinicia a posição mecânica por segurança [cite: 389]
            // Aqui podes opcionalmente levantar uma flag de erro para avisar o utilizador
        }
    }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART3) {
        // O envio terminou com sucesso!
        tx_pronto = 1; // Avisa o main que já podemos enviar nova mensagem
    }
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart,uint16_t Size) {
    if (huart->Instance == USART3) {

    	rx_length = Size;
       comando_pronto= 1; //Avisa que chegou 1 byte
    }
}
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
