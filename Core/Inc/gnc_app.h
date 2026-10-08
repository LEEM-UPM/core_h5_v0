#ifndef GNC_APP_H
#define GNC_APP_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "nav.h"
#include "state_machine.h"
#include "gc.h"
#include "core_fdcan.h"

/**
 * @brief Input Sensor Data feeding structure
 */
typedef struct {
    /* Low-G IMU (WSEN-ISDS) - 400 Hz */
    float accel_lowg_mps2[3];
    float gyro_rps[3];
    float temp_lowg_C;
    double timestamp_lowg_s;
    bool has_new_lowg;

    /* High-G IMU (LSM6DSV32X) - 400 Hz */
    float accel_highg_mps2[3];
    double timestamp_highg_s;
    bool has_new_highg;

    /* Barometer (WSEN-PADS) - 66.7 Hz / 75 Hz */
    float press_pa;
    float alt_msl_m;
    float temp_baro_C;
    double timestamp_baro_s;
    bool has_new_baro;

    /* GNSS (MAX-M10S) - 10 Hz */
    double pos_lla[3];
    float vel_ned[3];
    uint8_t fix_type;
    uint8_t num_sats;
    bool has_new_gnss;
} gnc_sensor_inputs_t;

/**
 * @brief Telemetry command buffer structure
 */
typedef struct {
    uint8_t cmd_id;
    float cmd_param;
    uint8_t cmd_valid;
} gnc_telemetry_cmd_t;

/**
 * @brief Initialize all GNC modules: nav_initialize(), state_machine_initialize(), gc_initialize()
 */
void gnc_app_init(void);

/**
 * @brief Feed Low-G IMU measurement (WSEN-ISDS)
 */
void gnc_app_feed_lowg_imu(const float accel[3], const float gyro[3], float temp_C, double timestamp_s);

/**
 * @brief Feed High-G IMU measurement (LSM6DSV32X)
 */
void gnc_app_feed_highg_imu(const float accel[3], double timestamp_s);

/**
 * @brief Feed Barometer measurement (WSEN-PADS)
 */
void gnc_app_feed_barometer(float press_pa, float alt_msl_m, float temp_C, double timestamp_s);

/**
 * @brief Feed GNSS measurement (MAX-M10S)
 */
void gnc_app_feed_gnss(const double pos_lla[3], const float vel_ned[3], uint8_t fix_type, uint8_t num_sats);

/**
 * @brief Queue telemetry command
 */
void gnc_app_send_telemetry_cmd(uint8_t cmd_id, float cmd_param);

/**
 * @brief Main 400 Hz GNC Step Task:
 *        - Step 1: Fill nav_U with sensor data (data_valid=1 ONLY on ticks with new data)
 *        - Step 2: nav_step()
 *        - Step 3: Fill state_machine_U with nav_Y and telemetry
 *        - Step 4: state_machine_step()
 *        - Every 8 ticks (50 Hz): Fill gc_U (atomic copy), gc_step(), process actuators
 * 
 * @param current_time_s Current timestamp in seconds
 */
void gnc_app_step_400hz(double current_time_s);

/**
 * @brief Set Nav Tunables (Allowed ONLY in READY=0 or MAINTENANCE=1 rocket states)
 */
bool gnc_app_set_nav_tun(float rail_elev_deg, float rail_azim_deg);

/**
 * @brief Set State Machine Tunables (Allowed ONLY in READY=0 or MAINTENANCE=1 rocket states)
 */
bool gnc_app_set_sm_tun(float launch_accel_g_thr);

/**
 * @brief Set Guidance & Control Tunables (Allowed ONLY in READY=0 or MAINTENANCE=1 rocket states)
 */
bool gnc_app_set_gc_tun(float apogee_target_agl_m, float min_ctrl_alt_agl_m, float main_deploy_alt_agl_m, float drogue_delay_s);

/**
 * @brief Get current rocket state (0=READY, 1=MAINTENANCE, 2=FLIGHT, 3=FAULT)
 */
int32_t gnc_app_get_rocket_state(void);

#ifdef __cplusplus
}
#endif

#endif /* GNC_APP_H */
