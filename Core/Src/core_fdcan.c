#include "core_fdcan.h"
#include <string.h>

static core_fdcan_rx_data_t g_core_rx_data = {0};

uint32_t core_fdcan_bytes_to_dlc(uint32_t num_bytes) {
    if (num_bytes == 0)  return FDCAN_DLC_BYTES_0;
    if (num_bytes == 1)  return FDCAN_DLC_BYTES_1;
    if (num_bytes == 2)  return FDCAN_DLC_BYTES_2;
    if (num_bytes == 3)  return FDCAN_DLC_BYTES_3;
    if (num_bytes == 4)  return FDCAN_DLC_BYTES_4;
    if (num_bytes == 5)  return FDCAN_DLC_BYTES_5;
    if (num_bytes == 6)  return FDCAN_DLC_BYTES_6;
    if (num_bytes == 7)  return FDCAN_DLC_BYTES_7;
    if (num_bytes == 8)  return FDCAN_DLC_BYTES_8;
    if (num_bytes <= 12) return FDCAN_DLC_BYTES_12;
    if (num_bytes <= 16) return FDCAN_DLC_BYTES_16;
    if (num_bytes <= 20) return FDCAN_DLC_BYTES_20;
    if (num_bytes <= 24) return FDCAN_DLC_BYTES_24;
    if (num_bytes <= 32) return FDCAN_DLC_BYTES_32;
    if (num_bytes <= 48) return FDCAN_DLC_BYTES_48;
    return FDCAN_DLC_BYTES_64;
}

uint32_t core_fdcan_dlc_to_bytes(uint32_t dlc) {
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
        default:                 return 8;
    }
}

HAL_StatusTypeDef core_fdcan_init(FDCAN_HandleTypeDef *hfdcan) {
    if (!hfdcan) {
        return HAL_ERROR;
    }

    /* 1. Transceiver Standby Pins (TCAN1044 / CAN transceivers)
       STB = LOW -> Normal Operation mode */
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_3 | GPIO_PIN_4, GPIO_PIN_RESET);

    /* 2. Configure Acceptance Filters to accept IDs expected by CORE node (0x00 to 0x0A) */
    FDCAN_FilterTypeDef filter = {
        .IdType       = FDCAN_STANDARD_ID,
        .FilterIndex  = 0,
        .FilterType   = FDCAN_FILTER_RANGE,
        .FilterConfig = FDCAN_FILTER_TO_RXFIFO0,
        .FilterID1    = 0x000,
        .FilterID2    = 0x00A
    };

    HAL_StatusTypeDef status = HAL_FDCAN_ConfigFilter(hfdcan, &filter);
    if (status != HAL_OK) {
        return status;
    }

    /* Configure global filter to reject non-matching standard frames and remote frames */
    status = HAL_FDCAN_ConfigGlobalFilter(hfdcan, FDCAN_REJECT, FDCAN_REJECT, FDCAN_REJECT_REMOTE, FDCAN_REJECT_REMOTE);
    if (status != HAL_OK) {
        return status;
    }

    /* 3. Activate RX FIFO0 Interrupt notification */
    status = HAL_FDCAN_ActivateNotification(hfdcan, FDCAN_IT_RX_FIFO0_NEW_MESSAGE, 0);
    if (status != HAL_OK) {
        return status;
    }

    /* 4. Start FDCAN peripheral */
    status = HAL_FDCAN_Start(hfdcan);
    return status;
}

HAL_StatusTypeDef core_fdcan_send_airbrake_out(FDCAN_HandleTypeDef *hfdcan, const struct ASPID_FDCAN_NETWORK_airbrake_out_t *msg) {
    if (!hfdcan || !msg) return HAL_ERROR;

    uint8_t payload[ASPID_FDCAN_NETWORK_AIRBRAKE_OUT_LENGTH];
    int packed_size = ASPID_FDCAN_NETWORK_airbrake_out_pack(payload, msg, sizeof(payload));
    if (packed_size < 0) {
        g_core_rx_data.error_count++;
        return HAL_ERROR;
    }

    FDCAN_TxHeaderTypeDef hdr = {
        .Identifier          = ASPID_FDCAN_NETWORK_AIRBRAKE_OUT_FRAME_ID,
        .IdType              = FDCAN_STANDARD_ID,
        .TxFrameType         = FDCAN_DATA_FRAME,
        .DataLength          = core_fdcan_bytes_to_dlc(ASPID_FDCAN_NETWORK_AIRBRAKE_OUT_LENGTH),
        .ErrorStateIndicator = FDCAN_ESI_ACTIVE,
        .BitRateSwitch       = FDCAN_BRS_OFF,
        .FDFormat            = FDCAN_FD_CAN,
        .TxEventFifoControl  = FDCAN_NO_TX_EVENTS,
        .MessageMarker       = 0
    };

    HAL_StatusTypeDef status = HAL_FDCAN_AddMessageToTxFifoQ(hfdcan, &hdr, payload);
    if (status == HAL_OK) {
        g_core_rx_data.total_tx_count++;
    } else {
        g_core_rx_data.error_count++;
    }
    return status;
}

HAL_StatusTypeDef core_fdcan_send_rf_out(FDCAN_HandleTypeDef *hfdcan, const struct ASPID_FDCAN_NETWORK_rf_out_t *msg) {
    if (!hfdcan || !msg) return HAL_ERROR;

    uint8_t payload[ASPID_FDCAN_NETWORK_RF_OUT_LENGTH];
    int packed_size = ASPID_FDCAN_NETWORK_rf_out_pack(payload, msg, sizeof(payload));
    if (packed_size < 0) {
        g_core_rx_data.error_count++;
        return HAL_ERROR;
    }

    FDCAN_TxHeaderTypeDef hdr = {
        .Identifier          = ASPID_FDCAN_NETWORK_RF_OUT_FRAME_ID,
        .IdType              = FDCAN_STANDARD_ID,
        .TxFrameType         = FDCAN_DATA_FRAME,
        .DataLength          = core_fdcan_bytes_to_dlc(ASPID_FDCAN_NETWORK_RF_OUT_LENGTH),
        .ErrorStateIndicator = FDCAN_ESI_ACTIVE,
        .BitRateSwitch       = FDCAN_BRS_OFF,
        .FDFormat            = FDCAN_FD_CAN,
        .TxEventFifoControl  = FDCAN_NO_TX_EVENTS,
        .MessageMarker       = 0
    };

    HAL_StatusTypeDef status = HAL_FDCAN_AddMessageToTxFifoQ(hfdcan, &hdr, payload);
    if (status == HAL_OK) {
        g_core_rx_data.total_tx_count++;
    } else {
        g_core_rx_data.error_count++;
    }
    return status;
}

HAL_StatusTypeDef core_fdcan_send_pyro_out(FDCAN_HandleTypeDef *hfdcan, const struct ASPID_FDCAN_NETWORK_pyro_out_t *msg) {
    if (!hfdcan || !msg) return HAL_ERROR;

    uint8_t payload[ASPID_FDCAN_NETWORK_PYRO_OUT_LENGTH];
    int packed_size = ASPID_FDCAN_NETWORK_pyro_out_pack(payload, msg, sizeof(payload));
    if (packed_size < 0) {
        g_core_rx_data.error_count++;
        return HAL_ERROR;
    }

    FDCAN_TxHeaderTypeDef hdr = {
        .Identifier          = ASPID_FDCAN_NETWORK_PYRO_OUT_FRAME_ID,
        .IdType              = FDCAN_STANDARD_ID,
        .TxFrameType         = FDCAN_DATA_FRAME,
        .DataLength          = core_fdcan_bytes_to_dlc(ASPID_FDCAN_NETWORK_PYRO_OUT_LENGTH),
        .ErrorStateIndicator = FDCAN_ESI_ACTIVE,
        .BitRateSwitch       = FDCAN_BRS_OFF,
        .FDFormat            = FDCAN_FD_CAN,
        .TxEventFifoControl  = FDCAN_NO_TX_EVENTS,
        .MessageMarker       = 0
    };

    HAL_StatusTypeDef status = HAL_FDCAN_AddMessageToTxFifoQ(hfdcan, &hdr, payload);
    if (status == HAL_OK) {
        g_core_rx_data.total_tx_count++;
    } else {
        g_core_rx_data.error_count++;
    }
    return status;
}

void core_fdcan_rx_callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo0ITs) {
    if (RxFifo0ITs & FDCAN_IT_RX_FIFO0_NEW_MESSAGE) {
        FDCAN_RxHeaderTypeDef rx_header;
        uint8_t rx_payload[64];

        while (HAL_FDCAN_GetRxFifoFillLevel(hfdcan, FDCAN_RX_FIFO0) > 0) {
            if (HAL_FDCAN_GetRxMessage(hfdcan, FDCAN_RX_FIFO0, &rx_header, rx_payload) == HAL_OK) {
                uint32_t payload_len = core_fdcan_dlc_to_bytes(rx_header.DataLength);
                uint32_t now = HAL_GetTick();

                switch (rx_header.Identifier) {
                    case ASPID_FDCAN_NETWORK_GNSS_OUT_FRAME_ID:
                        if (ASPID_FDCAN_NETWORK_gnss_out_unpack(&g_core_rx_data.gnss, rx_payload, payload_len) == 0) {
                            g_core_rx_data.flags.gnss_updated = true;
                            g_core_rx_data.timestamps.gnss_tick = now;
                            g_core_rx_data.total_rx_count++;
                        }
                        break;

                    case ASPID_FDCAN_NETWORK_IMU_OUT_FRAME_ID:
                        if (ASPID_FDCAN_NETWORK_imu_out_unpack(&g_core_rx_data.imu, rx_payload, payload_len) == 0) {
                            g_core_rx_data.flags.imu_updated = true;
                            g_core_rx_data.timestamps.imu_tick = now;
                            g_core_rx_data.total_rx_count++;
                        }
                        break;

                    case ASPID_FDCAN_NETWORK_IMU_HIGH_G_OUT_FRAME_ID:
                        if (ASPID_FDCAN_NETWORK_imu_high_g_out_unpack(&g_core_rx_data.imu_high_g, rx_payload, payload_len) == 0) {
                            g_core_rx_data.flags.imu_high_g_updated = true;
                            g_core_rx_data.timestamps.imu_high_g_tick = now;
                            g_core_rx_data.total_rx_count++;
                        }
                        break;

                    case ASPID_FDCAN_NETWORK_BAR_OUT_FRAME_ID:
                        if (ASPID_FDCAN_NETWORK_bar_out_unpack(&g_core_rx_data.bar, rx_payload, payload_len) == 0) {
                            g_core_rx_data.flags.bar_updated = true;
                            g_core_rx_data.timestamps.bar_tick = now;
                            g_core_rx_data.total_rx_count++;
                        }
                        break;

                    case ASPID_FDCAN_NETWORK_VSENSING_OUT_FRAME_ID:
                        if (ASPID_FDCAN_NETWORK_vsensing_out_unpack(&g_core_rx_data.vsensing, rx_payload, payload_len) == 0) {
                            g_core_rx_data.flags.vsensing_updated = true;
                            g_core_rx_data.timestamps.vsensing_tick = now;
                            g_core_rx_data.total_rx_count++;
                        }
                        break;

                    case ASPID_FDCAN_NETWORK_ISENSING_OUT_FRAME_ID:
                        if (ASPID_FDCAN_NETWORK_isensing_out_unpack(&g_core_rx_data.isensing, rx_payload, payload_len) == 0) {
                            g_core_rx_data.flags.isensing_updated = true;
                            g_core_rx_data.timestamps.isensing_tick = now;
                            g_core_rx_data.total_rx_count++;
                        }
                        break;

                    case ASPID_FDCAN_NETWORK_CONFIG_OUT_FRAME_ID:
                        if (ASPID_FDCAN_NETWORK_config_out_unpack(&g_core_rx_data.config, rx_payload, payload_len) == 0) {
                            g_core_rx_data.flags.config_updated = true;
                            g_core_rx_data.timestamps.config_tick = now;
                            g_core_rx_data.total_rx_count++;
                        }
                        break;

                    case ASPID_FDCAN_NETWORK_EMER_DEPLOY_OUT_FRAME_ID:
                        if (ASPID_FDCAN_NETWORK_emer_deploy_out_unpack(&g_core_rx_data.emer_deploy, rx_payload, payload_len) == 0) {
                            g_core_rx_data.flags.emer_deploy_updated = true;
                            g_core_rx_data.timestamps.emer_deploy_tick = now;
                            g_core_rx_data.total_rx_count++;
                        }
                        break;

                    default:
                        break;
                }
            }
        }
    }
}

const core_fdcan_rx_data_t* core_fdcan_get_rx_data(void) {
    return &g_core_rx_data;
}

void core_fdcan_clear_updated_flags(void) {
    g_core_rx_data.flags.gnss_updated = false;
    g_core_rx_data.flags.imu_updated = false;
    g_core_rx_data.flags.imu_high_g_updated = false;
    g_core_rx_data.flags.bar_updated = false;
    g_core_rx_data.flags.vsensing_updated = false;
    g_core_rx_data.flags.isensing_updated = false;
    g_core_rx_data.flags.config_updated = false;
    g_core_rx_data.flags.emer_deploy_updated = false;
}

void HAL_FDCAN_RxFifo0Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo0ITs) {
    core_fdcan_rx_callback(hfdcan, RxFifo0ITs);
}
