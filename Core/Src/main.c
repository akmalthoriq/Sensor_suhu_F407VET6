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
#include "fatfs.h"
#include "usb_device.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "usbd_cdc_if.h" // Supaya bisa kirim data ke USB
#include <stdio.h>       // Untuk sprintf
#include <string.h>      // Untuk strlen
#include "fatfs.h"   // Middleware SD Card
#include <math.h>    // Untuk fungsi fabs()
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
RTC_HandleTypeDef hrtc;

SD_HandleTypeDef hsd;

TIM_HandleTypeDef htim1;

/* USER CODE BEGIN PV */
char msg[128];
char rx_data[30];                                // Untuk mengolah perintah yang masuk
FATFS fs;           // Objek File System
FIL fil;            // Objek File
FRESULT fresult;    // Variabel pengecek status/error
char log_buffer[128];
float suhu_sebelumnya = 0; // Pembanding untuk deteksi perubahan
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM1_Init(void);
static void MX_RTC_Init(void);
static void MX_SDIO_SD_Init(void);
/* USER CODE BEGIN PFP */
void DS18B20_Start_Conversion(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin);
float DS18B20_Read_Result(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin);

void Simpan_Ke_SD(char *teks);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
	RTC_TimeTypeDef sTime = {0};
	RTC_DateTypeDef sDate = {0};
//	char msg[150]; // Pastikan ukuran cukup besar (100) untuk menampung tanggal dan suhu
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  HAL_PWR_EnableBkUpAccess();
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_TIM1_Init();
  MX_USB_DEVICE_Init();
  MX_RTC_Init();
  MX_SDIO_SD_Init();
  MX_FATFS_Init();
  /* USER CODE BEGIN 2 */
    HAL_TIM_Base_Start(&htim1);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
    HAL_PWR_EnableBkUpAccess(); // Izinkan akses ke memori baterai

    // Anti-reset: Cek apakah RTC sudah pernah diset
    if (HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR1) != 0x32F2)
    {
        sTime.Hours = 15; // Sesuaikan jam sekarang
        sTime.Minutes = 30;
        sTime.Seconds = 0;
        HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
        HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR1, 0x32F2);
    }

    /* USER CODE BEGIN WHILE */
      while (1)
      {
        // 1. Perintahkan SEMUA sensor untuk mulai konversi suhu
        DS18B20_Start_Conversion(GPIOA, DS18B20_1_Pin);
        DS18B20_Start_Conversion(GPIOA, DS18B20_2_Pin);
        DS18B20_Start_Conversion(GPIOA, DS18B20_3_Pin);

        // 2. TUNGGU proses konversi selesai (minimal 750ms untuk resolusi 12-bit)
        HAL_Delay(800);

        // 3. Ambil Waktu dari RTC
        HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
        HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);

        // 4. Baca hasil yang sudah jadi
        float t1 = DS18B20_Read_Result(GPIOA, DS18B20_1_Pin);
        float t2 = DS18B20_Read_Result(GPIOA, DS18B20_2_Pin);
        float t3 = DS18B20_Read_Result(GPIOA, DS18B20_3_Pin);

        // 5. Format dan Kirim ke USB
        snprintf(log_buffer, sizeof(log_buffer), "20%02d-%02d-%02d,%02d:%02d:%02d,%.2f,%.2f,%.2f\r\n",
                 sDate.Year, sDate.Month, sDate.Date,
                 sTime.Hours, sTime.Minutes, sTime.Seconds,
                 t1, t2, t3);

        CDC_Transmit_FS((uint8_t*)log_buffer, strlen(log_buffer));

        // 6. Simpan ke SD Card (Hanya jika perubahan suhu signifikan)
        // Ini dipanggil PALING AKHIR agar tidak mengganggu timing pembacaan sensor berikutnya
        if (fabs(t1 - suhu_sebelumnya) >= 0.1) {
            Simpan_Ke_SD(log_buffer);
            suhu_sebelumnya = t1;
        }

        HAL_Delay(200); // Sisa delay agar total loop sekitar 1 detik lebih
        /* USER CODE END WHILE */
    }
    /* USER CODE BEGIN 3 */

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
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI|RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 7;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief RTC Initialization Function
  * @param None
  * @retval None
  */
static void MX_RTC_Init(void)
{

  /* USER CODE BEGIN RTC_Init 0 */
  // Deklarasi variabel agar tidak error build
  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};
  /* USER CODE END RTC_Init 0 */

//  RTC_TimeTypeDef sTime = {0};
//  RTC_DateTypeDef sDate = {0};

  /* USER CODE BEGIN RTC_Init 1 */

  /* USER CODE END RTC_Init 1 */

  /** Initialize RTC Only
  */
  hrtc.Instance = RTC;
  hrtc.Init.HourFormat = RTC_HOURFORMAT_24;
  hrtc.Init.AsynchPrediv = 127;
  hrtc.Init.SynchPrediv = 255;
  hrtc.Init.OutPut = RTC_OUTPUT_DISABLE;
  hrtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
  hrtc.Init.OutPutType = RTC_OUTPUT_TYPE_OPENDRAIN;
  if (HAL_RTC_Init(&hrtc) != HAL_OK)
  {
    Error_Handler();
  }

  /* USER CODE BEGIN Check_RTC_BKUP */
  if (HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR1) != 0x32F2)
  {
      // HANYA jalan jika baterai dicabut/kosong
      sTime.Hours = 15;
      sTime.Minutes = 30;
      sTime.Seconds = 0;
      HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN);

      sDate.WeekDay = RTC_WEEKDAY_MONDAY;
      sDate.Month = RTC_MONTH_FEBRUARY;
      sDate.Date = 5;
      sDate.Year = 26;
      HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN);

      HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR1, 0x32F2);
  }
  /* USER CODE END Check_RTC_BKUP */

  /** Initialize RTC and set the Time and Date
  */
  sTime.Hours = 0x0;
  sTime.Minutes = 0x0;
  sTime.Seconds = 0x0;
  sTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
  sTime.StoreOperation = RTC_STOREOPERATION_RESET;
  if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BCD) != HAL_OK)
  {
    Error_Handler();
  }
  sDate.WeekDay = RTC_WEEKDAY_MONDAY;
  sDate.Month = RTC_MONTH_JANUARY;
  sDate.Date = 0x1;
  sDate.Year = 0x0;

  if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BCD) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN RTC_Init 2 */

  /* USER CODE END RTC_Init 2 */

}

/**
  * @brief SDIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_SDIO_SD_Init(void)
{

  /* USER CODE BEGIN SDIO_Init 0 */

  /* USER CODE END SDIO_Init 0 */

  /* USER CODE BEGIN SDIO_Init 1 */

  /* USER CODE END SDIO_Init 1 */
  hsd.Instance = SDIO;
  hsd.Init.ClockEdge = SDIO_CLOCK_EDGE_RISING;
  hsd.Init.ClockBypass = SDIO_CLOCK_BYPASS_DISABLE;
  hsd.Init.ClockPowerSave = SDIO_CLOCK_POWER_SAVE_DISABLE;
  hsd.Init.BusWide = SDIO_BUS_WIDE_1B;
  hsd.Init.HardwareFlowControl = SDIO_HARDWARE_FLOW_CONTROL_DISABLE;
  hsd.Init.ClockDiv = 0;
  /* USER CODE BEGIN SDIO_Init 2 */

  /* USER CODE END SDIO_Init 2 */

}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 168-1;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 65535;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */

  /* USER CODE END TIM1_Init 2 */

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
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, DS18B20_1_Pin|DS18B20_2_Pin|DS18B20_3_Pin, GPIO_PIN_SET);

  /*Configure GPIO pins : DS18B20_1_Pin DS18B20_2_Pin DS18B20_3_Pin */
  GPIO_InitStruct.Pin = DS18B20_1_Pin|DS18B20_2_Pin|DS18B20_3_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

// 1. Fungsi Delay Mikrodetik
void delay_us(uint16_t us) {
    __HAL_TIM_SET_COUNTER(&htim1, 0);
    while (__HAL_TIM_GET_COUNTER(&htim1) < us);
}

// 2. Fungsi Set Pin (Input/Output)
void Set_Pin_Output(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD; // Open Drain
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    HAL_GPIO_Init(GPIOx, &GPIO_InitStruct);
}

// 3. Fungsi Komunikasi Dasar DS18B20
uint8_t DS18B20_Start_Multi(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin) {
    uint8_t Response = 0;
    Set_Pin_Output(GPIOx, GPIO_Pin);
    HAL_GPIO_WritePin(GPIOx, GPIO_Pin, 0);
    delay_us(480);
    HAL_GPIO_WritePin(GPIOx, GPIO_Pin, 1);
    delay_us(80);
    if (!(HAL_GPIO_ReadPin(GPIOx, GPIO_Pin))) Response = 1;
    delay_us(400);
    return Response;
}

void DS18B20_Write_Multi(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin, uint8_t data) {
    Set_Pin_Output(GPIOx, GPIO_Pin);
    for (int i=0; i<8; i++) {
        if ((data & (1<<i)) != 0) {
            HAL_GPIO_WritePin(GPIOx, GPIO_Pin, 0);
            delay_us(1);
            HAL_GPIO_WritePin(GPIOx, GPIO_Pin, 1);
            delay_us(60);
        } else {
            HAL_GPIO_WritePin(GPIOx, GPIO_Pin, 0);
            delay_us(60);
            HAL_GPIO_WritePin(GPIOx, GPIO_Pin, 1);
        }
    }
}

uint8_t DS18B20_Read_Multi(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin) {
    uint8_t value = 0;
    for (int i=0; i<8; i++) {
        Set_Pin_Output(GPIOx, GPIO_Pin);
        HAL_GPIO_WritePin(GPIOx, GPIO_Pin, 0);
        delay_us(2);
        HAL_GPIO_WritePin(GPIOx, GPIO_Pin, 1);
        delay_us(10);
        if (HAL_GPIO_ReadPin(GPIOx, GPIO_Pin)) value |= (1<<i);
        delay_us(50);
    }
    return value;
}

// 4. Fungsi Utama yang dipanggil di Main Loop
void DS18B20_Start_Conversion(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin) {
    if (DS18B20_Start_Multi(GPIOx, GPIO_Pin)) {
        DS18B20_Write_Multi(GPIOx, GPIO_Pin, 0xCC); // Skip ROM
        DS18B20_Write_Multi(GPIOx, GPIO_Pin, 0x44); // Convert T
    }
}

float DS18B20_Read_Result(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin) {
    uint8_t LSB, MSB;
    if (DS18B20_Start_Multi(GPIOx, GPIO_Pin)) {
        DS18B20_Write_Multi(GPIOx, GPIO_Pin, 0xCC); // Skip ROM
        DS18B20_Write_Multi(GPIOx, GPIO_Pin, 0xBE); // Read Scratchpad
        LSB = DS18B20_Read_Multi(GPIOx, GPIO_Pin);
        MSB = DS18B20_Read_Multi(GPIOx, GPIO_Pin);
        int16_t temp_raw = (MSB << 8) | LSB;
        return (float)temp_raw / 16.0;
    }
    return -99.0;
}

// 5. Fungsi Sinkronisasi Waktu via USB
void Sync_RTC_From_USB(char *data) {
    int day, month, year, hour, min, sec;
    int year_full;

    // Mencoba membaca format 2026 (year_full)
    // Format yang dikirim: 22-12-2026-12-32-33
    if (sscanf(data, "%d-%d-%d-%d-%d-%d", &day, &month, &year_full, &hour, &min, &sec) == 6) {

        // Jika user mengirim 2026, kita ambil 2 digit terakhirnya saja (26)
        if (year_full > 100) {
            year = year_full % 100;
        } else {
            year = year_full;
        }

        RTC_TimeTypeDef sTimeSet = {0};
        RTC_DateTypeDef sDateSet = {0};

        sTimeSet.Hours = (uint8_t)hour;
        sTimeSet.Minutes = (uint8_t)min;
        sTimeSet.Seconds = (uint8_t)sec;
        sTimeSet.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
        sTimeSet.StoreOperation = RTC_STOREOPERATION_RESET;
        HAL_RTC_SetTime(&hrtc, &sTimeSet, RTC_FORMAT_BIN);

        sDateSet.Date = (uint8_t)day;
        sDateSet.Month = (uint8_t)month;
        sDateSet.Year = (uint8_t)year;
        sDateSet.WeekDay = RTC_WEEKDAY_MONDAY;
        HAL_RTC_SetDate(&hrtc, &sDateSet, RTC_FORMAT_BIN);

        // Tulis tanda ke backup register agar tidak reset saat reboot
        HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR1, 0x32F2);

        char confirm[] = "RTC Synced Successfully!\r\n";
        CDC_Transmit_FS((uint8_t*)confirm, strlen(confirm));
    }
}

// 6. Simpan ke sd card
void Simpan_Ke_SD(char *teks) {
    // Gunakan 0 (mount saat dibutuhkan saja) agar program tidak hang jika SD Card dicabut
    if (f_mount(&fs, "/", 0) == FR_OK) {
        if (f_open(&fil, "LOG_SUHU.CSV", FA_OPEN_APPEND | FA_WRITE) == FR_OK) {
            f_puts(teks, &fil);
            f_close(&fil);
        }
        f_mount(NULL, "/", 0);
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
#ifdef USE_FULL_ASSERT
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
