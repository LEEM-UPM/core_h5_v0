#define testing true

#include <string.h>
#include <stdio.h>
#include "main.h"
#include "gpio.h"
#include "usart.h"
#include "fdcan.h"
#include "core_fdcan.h"
#include "gnc_app.h"

extern void SystemClock_Config(void);
extern void PeriphCommonClock_Config(void);

static void log_uart(const char *msg) {
  HAL_UART_Transmit(&huart5, (const uint8_t *)msg, strlen(msg), 100);
}

int main(void) {
  HAL_Init();
  SystemClock_Config();
  PeriphCommonClock_Config();

  MX_GPIO_Init();
  MX_UART5_Init();
  MX_FDCAN1_Init();
  MX_FDCAN2_Init();

  // Enablement PIN to use UART corresponding to camera 3
  HAL_GPIO_WritePin(CAM_EN_GPIO_Port, CAM_EN_Pin, GPIO_PIN_SET);

#if testing == true
  log_uart("\r\n=========================================\r\n");
  log_uart(" CORE MODULE GNC & FDCAN INTEGRATION \r\n");
  log_uart("=========================================\r\n");
#endif

  /* 1. Initialize CORE FDCAN Network */
  if (core_fdcan_init(&hfdcan1) != HAL_OK) {
    log_uart("[ERROR] FDCAN Init failed!\r\n");
  } else {
    log_uart("[INIT] FDCAN Network Ready (CAN FD Mode, 64-byte payload)\r\n");
  }

  /* 2. Initialize GNC Models (nav_initialize, state_machine_initialize, gc_initialize) */
  gnc_app_init();
  log_uart("[INIT] GNC Models Initialized (NAV, StateMachine, GC)\r\n");

  uint32_t last_400hz_tick = HAL_GetTick();

  while (1) {
    uint32_t now = HAL_GetTick();
    double current_time_s = (double)now / 1000.0;

    /* -------------------------------------------------------------
     * A. Process Incoming FDCAN Messages & Feed GNC Sensors
     * ------------------------------------------------------------- */
    const core_fdcan_rx_data_t *rx_data = core_fdcan_get_rx_data();

    // 1. GNSS_out (ID 0x00, 64 bytes) received from AVIONICS
    if (rx_data->flags.gnss_updated) {
      double pos_lla[3] = {0.0, 0.0, 0.0};
      float vel_ned[3] = {0.0f, 0.0f, 0.0f};
      // Extract unpacked cantools signal: rx_data->gnss.gnss_out_sig492
      (void)rx_data->gnss.gnss_out_sig492;
      gnc_app_feed_gnss(pos_lla, vel_ned, 3, 10);
    }

    // 2. IMU_out (ID 0x01, 64 bytes) received from AVIONICS
    if (rx_data->flags.imu_updated) {
      float accel[3] = {0.0f, 0.0f, -9.81f};
      float gyro[3] = {0.0f, 0.0f, 0.0f};
      // Extract unpacked cantools signal: rx_data->imu.imu_out_sig114
      (void)rx_data->imu.imu_out_sig114;
      gnc_app_feed_lowg_imu(accel, gyro, 25.0f, current_time_s);
    }

    // 3. IMU_HIGH_G_out (ID 0x02, 64 bytes) received from AVIONICS
    if (rx_data->flags.imu_high_g_updated) {
      float accel_hg[3] = {0.0f, 0.0f, -9.81f};
      // Extract unpacked cantools signal: rx_data->imu_high_g.imu_high_g_out_sig164
      (void)rx_data->imu_high_g.imu_high_g_out_sig164;
      gnc_app_feed_highg_imu(accel_hg, current_time_s);
    }

    // 4. BAR_out (ID 0x03, 64 bytes) received from AVIONICS
    if (rx_data->flags.bar_updated) {
      // Extract unpacked cantools signal: rx_data->bar.bar_out_sig484
      (void)rx_data->bar.bar_out_sig484;
      gnc_app_feed_barometer(101325.0f, 0.0f, 20.0f, current_time_s);
    }

    // 5. VSENSING_out (ID 0x07, 32 bytes) & ISENSING_out (ID 0x08, 32 bytes) received from POWER
    if (rx_data->flags.vsensing_updated || rx_data->flags.isensing_updated) {
      (void)rx_data->vsensing.vsensing_out_sig452;
      (void)rx_data->isensing.isensing_out_sig402;
    }

    // 6. CONFIG_out (ID 0x09, 64 bytes) received from RF
    if (rx_data->flags.config_updated) {
      (void)rx_data->config.config_out_sig168;
    }

    core_fdcan_clear_updated_flags();

    /* -------------------------------------------------------------
     * B. 400 Hz GNC Step Task (Period: 2.5 ms)
     * ------------------------------------------------------------- */
    if ((now - last_400hz_tick) >= 2) { // 400 Hz tick (~2.5ms)
      last_400hz_tick = now;

      // Execute 400Hz GNC step (nav, state_machine, and 50Hz gc)
      gnc_app_step_400hz(current_time_s);
    }
  }
}