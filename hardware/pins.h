#pragma once

// =============================================================================
// GAY NGUOI MU - Pin mapping (Freenove ESP32-S3 + camera OV2640 tich hop)
// Tham chieu: README.md, mo_ta_ket_noi_chan_PCB.txt
// KHONG dung cac chan camera cho ngoai vi khac.
// =============================================================================

// --- Camera (Freenove ESP32-S3 WROOM) ---
#define CAM_PWDN_GPIO_NUM     -1
#define CAM_RESET_GPIO_NUM    -1
#define CAM_XCLK_GPIO_NUM     15
#define CAM_SIOD_GPIO_NUM     4
#define CAM_SIOC_GPIO_NUM     5
#define CAM_Y9_GPIO_NUM       16
#define CAM_Y8_GPIO_NUM       17
#define CAM_Y7_GPIO_NUM       18
#define CAM_Y6_GPIO_NUM       12
#define CAM_Y5_GPIO_NUM       10
#define CAM_Y4_GPIO_NUM       8
#define CAM_Y3_GPIO_NUM       9
#define CAM_Y2_GPIO_NUM       11
#define CAM_VSYNC_GPIO_NUM    6
#define CAM_HREF_GPIO_NUM     7
#define CAM_PCLK_GPIO_NUM     13

// --- Gậy thông minh (PCB) ---
#define PIN_BTN_SOS           0
#define PIN_LED_SOS           14
#define PIN_SR04_TRIG         1
#define PIN_SR04_ECHO         2
#define PIN_BAT_ADC           3

// --- Module SIM (UART) ---
#define PIN_SIM_RST           4   // Trung GPIO voi SIOD camera - chi dung khi khong bat camera
#define PIN_SIM_TX            46
#define PIN_SIM_RX            45

// --- GPS (UART) ---
#define PIN_GPS_RX            39
#define PIN_GPS_TX            40

// --- Loa I2S (MAX98357A) ---
#define PIN_I2S_DIN           21
#define PIN_I2S_LRCLK         41
#define PIN_I2S_BCLK          42

// --- LED tren board Freenove (NeoPixel tich hop, neu can) ---
#define PIN_BOARD_NEOPIXEL    48
