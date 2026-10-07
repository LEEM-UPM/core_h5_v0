#include "gpio.h"
#include "main.h"
#include "stm32h7xx_hal_gpio.h"
#include "fdcan.h"
#include "ASPID_FDCAN_NETWORK.h"
#include "Code_V_1_1_2/GuidanceControl_ert_rtw/GuidanceControl.h"
#include "Code_V_1_1_2/Navigation_ert_rtw/Navigation.h"
#include "Code_V_1_1_2/StateMachine_ert_rtw/StateMachine.h"

extern void SystemClock_Config(void);
extern void PeriphCommonClock_Config(void);

/**
 * @brief  Unpacks incoming FDCAN frames from Avionics, RF, and Power boards 
 *         and feeds decoded sensor data into Navigation & State Machine input structures.
 */
void process_fdcan_frame(uint32_t identifier, const uint8_t *data, size_t len) {
    switch (identifier) {
        case ASPID_FDCAN_NETWORK_GNSS_OUT_FRAME_ID: {
            struct ASPID_FDCAN_NETWORK_gnss_out_t msg;
            if (ASPID_FDCAN_NETWORK_gnss_out_unpack(&msg, data, len) == 0) {
                // Populate Navigation GNSS inputs
                Navigation_U.NavIn.gnss.data_valid = 1;
            }
            break;
        }

        case ASPID_FDCAN_NETWORK_IMU_OUT_FRAME_ID: {
            struct ASPID_FDCAN_NETWORK_imu_out_t msg;
            if (ASPID_FDCAN_NETWORK_imu_out_unpack(&msg, data, len) == 0) {
                // Populate Navigation Low-G IMU inputs
                Navigation_U.NavIn.imu_lowg.data_valid = 1;
            }
            break;
        }

        case ASPID_FDCAN_NETWORK_IMU_HIGH_G_OUT_FRAME_ID: {
            struct ASPID_FDCAN_NETWORK_imu_high_g_out_t msg;
            if (ASPID_FDCAN_NETWORK_imu_high_g_out_unpack(&msg, data, len) == 0) {
                // Populate Navigation High-G IMU inputs
                Navigation_U.NavIn.imu_highg.data_valid = 1;
            }
            break;
        }

        case ASPID_FDCAN_NETWORK_CONFIG_OUT_FRAME_ID: {
            struct ASPID_FDCAN_NETWORK_config_out_t msg;
            if (ASPID_FDCAN_NETWORK_config_out_unpack(&msg, data, len) == 0) {
                // Populate RF Telemetry command into StateMachine & GuidanceControl
                StateMachine_U.SMIn.telemetry_cmd.cmd_valid = 1;
                GuidanceControl_U.GCIn.telemetry_cmd.cmd_valid = 1;
            }
            break;
        }

        default:
            break;
    }
}

/**
 * @brief  Executes the sequential GNC algorithm pipeline:
 *         1. Navigation -> estimates rocket state (Pos, Vel, Accel, Quat)
 *         2. State Machine -> evaluates flight state (Launch, Coast, Apogee, etc.)
 *         3. Guidance & Control -> calculates airbrake & pyro deployment commands
 */
void gnc_step_pipeline(void) {
    // 1. Step Navigation Model
    Navigation_step();

    // 2. Feed Navigation outputs into State Machine inputs
    for (int i = 0; i < 3; i++) {
        StateMachine_U.SMIn.pos_ned[i]    = Navigation_Y.NavOut.pos_ned[i];
        StateMachine_U.SMIn.vel_ned[i]    = Navigation_Y.NavOut.vel_ned[i];
        StateMachine_U.SMIn.accel_ned[i]  = Navigation_Y.NavOut.accel_ned[i];
        StateMachine_U.SMIn.accel_body[i] = Navigation_Y.NavOut.accel_body[i];
        StateMachine_U.SMIn.gyro_body[i]  = Navigation_Y.NavOut.gyro_body[i];
    }
    StateMachine_U.SMIn.gnss_age_s  = Navigation_Y.NavOut.gnss_age_s;
    StateMachine_U.SMIn.nav_valid   = Navigation_Y.NavOut.nav_valid;
    StateMachine_U.SMIn.timestamp_s = Navigation_Y.NavOut.timestamp_s;

    // 3. Step State Machine Model
    StateMachine_step();

    // 4. Feed Navigation & State Machine outputs into Guidance & Control inputs
    for (int i = 0; i < 3; i++) {
        GuidanceControl_U.GCIn.pos_ned[i]    = Navigation_Y.NavOut.pos_ned[i];
        GuidanceControl_U.GCIn.vel_ned[i]    = Navigation_Y.NavOut.vel_ned[i];
        GuidanceControl_U.GCIn.accel_ned[i]  = Navigation_Y.NavOut.accel_ned[i];
        GuidanceControl_U.GCIn.accel_body[i] = Navigation_Y.NavOut.accel_body[i];
    }
    GuidanceControl_U.GCIn.gnss_age_s   = Navigation_Y.NavOut.gnss_age_s;
    GuidanceControl_U.GCIn.nav_valid    = Navigation_Y.NavOut.nav_valid;
    GuidanceControl_U.GCIn.timestamp_s  = Navigation_Y.NavOut.timestamp_s;
    GuidanceControl_U.GCIn.rocket_state = StateMachine_Y.SMOut.rocket_state;

    // 5. Step Guidance & Control Model
    GuidanceControl_step();
}

static size_t fdcan_dlc_to_bytes(uint32_t dlc) {
    switch (dlc) {
        case FDCAN_DLC_BYTES_0:  return 0;
        case FDCAN_DLC_BYTES_1:  return 1;
        case FDCAN_DLC_BYTES_2:  return 2;
        case FDCAN_DLC_BYTES_3:  return 3;
        case FDCAN_DLC_BYTES_4:  return 4;
        case FDCAN_DLC_BYTES_5:  return 5;
        case FDCAN_DLC_BYTES_6:  return 6;
        case FDCAN_DLC_BYTES_7:  return 7;
        case FDCAN_DLC_BYTES_8:  return 8;
        case FDCAN_DLC_BYTES_12: return 12;
        case FDCAN_DLC_BYTES_16: return 16;
        case FDCAN_DLC_BYTES_20: return 20;
        case FDCAN_DLC_BYTES_24: return 24;
        case FDCAN_DLC_BYTES_32: return 32;
        case FDCAN_DLC_BYTES_48: return 48;
        case FDCAN_DLC_BYTES_64: return 64;
        default: return 64;
    }
}

/**
 * @brief  FDCAN Rx FIFO 0 interrupt callback.
 *         Invoked automatically by HAL_FDCAN_IRQHandler whenever a new CAN frame arrives.
 */
void HAL_FDCAN_RxFifo0Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo0ITs) {
    if ((RxFifo0ITs & FDCAN_IT_RX_FIFO0_NEW_MESSAGE) != 0U) {
        FDCAN_RxHeaderTypeDef rx_header;
        uint8_t rx_data[64];

        if (HAL_FDCAN_GetRxMessage(hfdcan, FDCAN_RX_FIFO0, &rx_header, rx_data) == HAL_OK) {
            size_t len = fdcan_dlc_to_bytes(rx_header.DataLength);
            process_fdcan_frame(rx_header.Identifier, rx_data, len);
        }
    }
}

/**
 * @brief  Packs and transmits Guidance & Control outputs over FDCAN to peripheral boards
 */
void gnc_send_outputs(void) {
    FDCAN_TxHeaderTypeDef TxHeader;
    TxHeader.IdType = FDCAN_STANDARD_ID;
    TxHeader.TxFrameType = FDCAN_DATA_FRAME;
    TxHeader.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    TxHeader.BitRateSwitch = FDCAN_BRS_OFF;
    TxHeader.FDFormat = FDCAN_CLASSIC_CAN;
    TxHeader.TxEventFifoControl = FDCAN_NO_TX_EVENTS;
    TxHeader.MessageMarker = 0;

    // Pack Airbrake command for Avionics (ID 0x04)
    struct ASPID_FDCAN_NETWORK_airbrake_out_t airbrake_msg;
    uint8_t airbrake_tx_buf[ASPID_FDCAN_NETWORK_AIRBRAKE_OUT_LENGTH];
    ASPID_FDCAN_NETWORK_airbrake_out_init(&airbrake_msg);
    airbrake_msg.airbrake_out_sig215 = (int32_t)GuidanceControl_Y.GCOut.airbrake_deg;
    if (ASPID_FDCAN_NETWORK_airbrake_out_pack(airbrake_tx_buf, &airbrake_msg, sizeof(airbrake_tx_buf)) >= 0) {
        TxHeader.Identifier = ASPID_FDCAN_NETWORK_AIRBRAKE_OUT_FRAME_ID;
        TxHeader.DataLength = FDCAN_DLC_BYTES_64;
        HAL_FDCAN_AddMessageToTxFifoQ(&hfdcan1, &TxHeader, airbrake_tx_buf);
    }

    // Pack Pyro / Recovery deployment flags for Power Board (ID 0x06)
    struct ASPID_FDCAN_NETWORK_pyro_out_t pyro_msg;
    uint8_t pyro_tx_buf[ASPID_FDCAN_NETWORK_PYRO_OUT_LENGTH];
    ASPID_FDCAN_NETWORK_pyro_out_init(&pyro_msg);
    pyro_msg.pyro_out_sig75 = GuidanceControl_Y.GCOut.drogue_deploy_flag | (GuidanceControl_Y.GCOut.main_deploy_flag << 1);
    if (ASPID_FDCAN_NETWORK_pyro_out_pack(pyro_tx_buf, &pyro_msg, sizeof(pyro_tx_buf)) >= 0) {
        TxHeader.Identifier = ASPID_FDCAN_NETWORK_PYRO_OUT_FRAME_ID;
        TxHeader.DataLength = FDCAN_DLC_BYTES_64;
        HAL_FDCAN_AddMessageToTxFifoQ(&hfdcan1, &TxHeader, pyro_tx_buf);
    }
}

/**
 * @brief  Configures FDCAN hardware filters, enables Rx FIFO interrupts, and starts FDCAN instances.
 */
static void FDCAN_Config_And_Start(void) {
    FDCAN_FilterTypeDef sFilterConfig;

    // Filter all network messages (0x00 to 0x0A) into Rx FIFO 0
    sFilterConfig.IdType = FDCAN_STANDARD_ID;
    sFilterConfig.FilterIndex = 0;
    sFilterConfig.FilterType = FDCAN_FILTER_RANGE;
    sFilterConfig.FilterConfig = FDCAN_FILTER_TO_RXFIFO0;
    sFilterConfig.FilterID1 = 0x00;
    sFilterConfig.FilterID2 = 0x0A;

    HAL_FDCAN_ConfigFilter(&hfdcan1, &sFilterConfig);
    HAL_FDCAN_ConfigFilter(&hfdcan2, &sFilterConfig);

    // Activate Rx FIFO 0 New Message interrupt notifications
    HAL_FDCAN_ActivateNotification(&hfdcan1, FDCAN_IT_RX_FIFO0_NEW_MESSAGE, 0);
    HAL_FDCAN_ActivateNotification(&hfdcan2, FDCAN_IT_RX_FIFO0_NEW_MESSAGE, 0);

    // Start FDCAN instances
    HAL_FDCAN_Start(&hfdcan1);
    HAL_FDCAN_Start(&hfdcan2);
}

int main(void) {
    HAL_Init();
    SystemClock_Config();
    PeriphCommonClock_Config();

    MX_GPIO_Init();
    MX_FDCAN1_Init();
    MX_FDCAN2_Init();

    // Configure filters, enable interrupts, and start FDCAN
    FDCAN_Config_And_Start();

    // Initialize Simulink Models
    Navigation_initialize();
    StateMachine_initialize();
    GuidanceControl_initialize();

    while (1) {
        // 1. FDCAN data is unpacked asynchronously in HAL_FDCAN_RxFifo0Callback interrupt

        // 2. Execute GNC pipeline
        gnc_step_pipeline();

        // 3. Send Output Commands over FDCAN
        gnc_send_outputs();
    }
}