#ifndef CORE_FDCAN_H
#define CORE_FDCAN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "fdcan.h"
#include "ASPID_FDCAN_NETWORK.h"
#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Container structure for all received FDCAN data relevant to the CORE node.
 */
typedef struct {
    /* Unpacked DBC message structures */
    struct ASPID_FDCAN_NETWORK_gnss_out_t       gnss;
    struct ASPID_FDCAN_NETWORK_imu_out_t        imu;
    struct ASPID_FDCAN_NETWORK_imu_high_g_out_t imu_high_g;
    struct ASPID_FDCAN_NETWORK_bar_out_t        bar;
    struct ASPID_FDCAN_NETWORK_vsensing_out_t   vsensing;
    struct ASPID_FDCAN_NETWORK_isensing_out_t   isensing;
    struct ASPID_FDCAN_NETWORK_config_out_t     config;
    struct ASPID_FDCAN_NETWORK_emer_deploy_out_t emer_deploy;

    /* Update flags (set to true upon reception of fresh frame) */
    struct {
        volatile bool gnss_updated;
        volatile bool imu_updated;
        volatile bool imu_high_g_updated;
        volatile bool bar_updated;
        volatile bool vsensing_updated;
        volatile bool isensing_updated;
        volatile bool config_updated;
        volatile bool emer_deploy_updated;
    } flags;

    /* Timestamps of last received frames (HAL_GetTick in ms) */
    struct {
        uint32_t gnss_tick;
        uint32_t imu_tick;
        uint32_t imu_high_g_tick;
        uint32_t bar_tick;
        uint32_t vsensing_tick;
        uint32_t isensing_tick;
        uint32_t config_tick;
        uint32_t emer_deploy_tick;
    } timestamps;

    /* Diagnostics counters */
    uint32_t total_rx_count;
    uint32_t total_tx_count;
    uint32_t error_count;
} core_fdcan_rx_data_t;

/**
 * @brief Initialize FDCAN peripheral for CORE node:
 *        - Enables transceiver STB pins (Normal mode).
 *        - Configures hardware standard ID acceptance filters.
 *        - Configures global filters to reject non-matching frames.
 *        - Activates RX FIFO0 interrupts.
 *        - Starts the FDCAN peripheral hardware.
 * 
 * @param hfdcan Pointer to FDCAN handle (e.g., &hfdcan1 or &hfdcan2)
 * @return HAL_StatusTypeDef HAL_OK if successful
 */
HAL_StatusTypeDef core_fdcan_init(FDCAN_HandleTypeDef *hfdcan);

/**
 * @brief Encode & Transmit AIRBRAKE_out message (ID 0x04, 64 bytes)
 * 
 * @param hfdcan Pointer to FDCAN handle
 * @param msg Pointer to signal structure
 * @return HAL_StatusTypeDef 
 */
HAL_StatusTypeDef core_fdcan_send_airbrake_out(FDCAN_HandleTypeDef *hfdcan, const struct ASPID_FDCAN_NETWORK_airbrake_out_t *msg);

/**
 * @brief Encode & Transmit RF_out message (ID 0x05, 64 bytes)
 * 
 * @param hfdcan Pointer to FDCAN handle
 * @param msg Pointer to signal structure
 * @return HAL_StatusTypeDef 
 */
HAL_StatusTypeDef core_fdcan_send_rf_out(FDCAN_HandleTypeDef *hfdcan, const struct ASPID_FDCAN_NETWORK_rf_out_t *msg);

/**
 * @brief Encode & Transmit PYRO_out message (ID 0x06, 64 bytes)
 * 
 * @param hfdcan Pointer to FDCAN handle
 * @param msg Pointer to signal structure
 * @return HAL_StatusTypeDef 
 */
HAL_StatusTypeDef core_fdcan_send_pyro_out(FDCAN_HandleTypeDef *hfdcan, const struct ASPID_FDCAN_NETWORK_pyro_out_t *msg);

/**
 * @brief ISR RX callback processor for incoming CAN FD frames
 * 
 * @param hfdcan Pointer to FDCAN handle
 * @param RxFifo0ITs Interrupt status flags
 */
void core_fdcan_rx_callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo0ITs);

/**
 * @brief Get read-only pointer to global CORE node network state
 * 
 * @return const core_fdcan_rx_data_t* 
 */
const core_fdcan_rx_data_t* core_fdcan_get_rx_data(void);

/**
 * @brief Clear updated flags for all received messages
 */
void core_fdcan_clear_updated_flags(void);

/**
 * @brief Convert raw byte count to STM32 FDCAN DLC define
 */
uint32_t core_fdcan_bytes_to_dlc(uint32_t num_bytes);

/**
 * @brief Convert STM32 FDCAN DLC define to byte length
 */
uint32_t core_fdcan_dlc_to_bytes(uint32_t dlc);

#ifdef __cplusplus
}
#endif

#endif /* CORE_FDCAN_H */
