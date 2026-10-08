#include "gnc_app.h"
#include <string.h>

static gnc_sensor_inputs_t g_gnc_inputs = {0};
static gnc_telemetry_cmd_t  g_gnc_tel_cmd = {0};

static uint32_t g_gnc_step_counter = 0;
static int32_t  g_prev_rocket_state = 0; // Previous cycle rocket state for nav_U

void gnc_app_init(void) {
    memset(&g_gnc_inputs, 0, sizeof(g_gnc_inputs));
    memset(&g_gnc_tel_cmd, 0, sizeof(g_gnc_tel_cmd));
    g_gnc_step_counter = 0;
    g_prev_rocket_state = 0;

    /* Initialize Embedded Coder generated models as specified in LEEME_INTEGRACION.txt */
    nav_initialize();
    state_machine_initialize();
    gc_initialize();
}

void gnc_app_feed_lowg_imu(const float accel[3], const float gyro[3], float temp_C, double timestamp_s) {
    g_gnc_inputs.accel_lowg_mps2[0] = accel[0];
    g_gnc_inputs.accel_lowg_mps2[1] = accel[1];
    g_gnc_inputs.accel_lowg_mps2[2] = accel[2];

    g_gnc_inputs.gyro_rps[0] = gyro[0];
    g_gnc_inputs.gyro_rps[1] = gyro[1];
    g_gnc_inputs.gyro_rps[2] = gyro[2];

    g_gnc_inputs.temp_lowg_C = temp_C;
    g_gnc_inputs.timestamp_lowg_s = timestamp_s;
    g_gnc_inputs.has_new_lowg = true;
}

void gnc_app_feed_highg_imu(const float accel[3], double timestamp_s) {
    g_gnc_inputs.accel_highg_mps2[0] = accel[0];
    g_gnc_inputs.accel_highg_mps2[1] = accel[1];
    g_gnc_inputs.accel_highg_mps2[2] = accel[2];

    g_gnc_inputs.timestamp_highg_s = timestamp_s;
    g_gnc_inputs.has_new_highg = true;
}

void gnc_app_feed_barometer(float press_pa, float alt_msl_m, float temp_C, double timestamp_s) {
    g_gnc_inputs.press_pa = press_pa;
    g_gnc_inputs.alt_msl_m = alt_msl_m;
    g_gnc_inputs.temp_baro_C = temp_C;
    g_gnc_inputs.timestamp_baro_s = timestamp_s;
    g_gnc_inputs.has_new_baro = true;
}

void gnc_app_feed_gnss(const double pos_lla[3], const float vel_ned[3], uint8_t fix_type, uint8_t num_sats) {
    g_gnc_inputs.pos_lla[0] = pos_lla[0];
    g_gnc_inputs.pos_lla[1] = pos_lla[1];
    g_gnc_inputs.pos_lla[2] = pos_lla[2];

    g_gnc_inputs.vel_ned[0] = vel_ned[0];
    g_gnc_inputs.vel_ned[1] = vel_ned[1];
    g_gnc_inputs.vel_ned[2] = vel_ned[2];

    g_gnc_inputs.fix_type = fix_type;
    g_gnc_inputs.num_sats = num_sats;
    g_gnc_inputs.has_new_gnss = true;
}

void gnc_app_send_telemetry_cmd(uint8_t cmd_id, float cmd_param) {
    g_gnc_tel_cmd.cmd_id = cmd_id;
    g_gnc_tel_cmd.cmd_param = cmd_param;
    g_gnc_tel_cmd.cmd_valid = 1;
}

static void gnc_app_actuate_outputs(void) {
    /* 1. Actuate Airbrake via FDCAN AIRBRAKE_out message (ID 0x04) */
    struct ASPID_FDCAN_NETWORK_airbrake_out_t airbrake_msg;
    // Map gc_Y.gc_out.actuator_cmd (0.0 to 1.0) into airbrake signal
    airbrake_msg.airbrake_out_sig215 = (int32_t)(gc_Y.gc_out.actuator_cmd * 1000.0f);
    core_fdcan_send_airbrake_out(&hfdcan1, &airbrake_msg);

    /* 2. Actuate Pyrotechnic channels via FDCAN PYRO_out message (ID 0x06) */
    if (gc_Y.gc_out.drogue_deploy_flag || gc_Y.gc_out.main_deploy_flag) {
        struct ASPID_FDCAN_NETWORK_pyro_out_t pyro_msg;
        pyro_msg.pyro_out_sig75 = (gc_Y.gc_out.main_deploy_flag ? 2 : 1);
        core_fdcan_send_pyro_out(&hfdcan1, &pyro_msg);
    }
}

void gnc_app_step_400hz(double current_time_s) {
    g_gnc_step_counter++;

    /* =========================================================================
     * STEP 1: Populate nav_U
     * CRITICAL: data_valid = 1 ONLY on the tick when fresh sensor data arrives!
     * CRITICAL: nav_U.nav_in.rocket_state MUST be the state from PREVIOUS cycle!
     * ========================================================================= */
    
    // Low-G IMU (WSEN-ISDS - 400 Hz)
    nav_U.nav_in.imu_lowg.accel_mps2[0] = g_gnc_inputs.accel_lowg_mps2[0];
    nav_U.nav_in.imu_lowg.accel_mps2[1] = g_gnc_inputs.accel_lowg_mps2[1];
    nav_U.nav_in.imu_lowg.accel_mps2[2] = g_gnc_inputs.accel_lowg_mps2[2];
    nav_U.nav_in.imu_lowg.gyro_rps[0]   = g_gnc_inputs.gyro_rps[0];
    nav_U.nav_in.imu_lowg.gyro_rps[1]   = g_gnc_inputs.gyro_rps[1];
    nav_U.nav_in.imu_lowg.gyro_rps[2]   = g_gnc_inputs.gyro_rps[2];
    nav_U.nav_in.imu_lowg.temp_C        = g_gnc_inputs.temp_lowg_C;
    nav_U.nav_in.imu_lowg.timestamp_s   = current_time_s;
    nav_U.nav_in.imu_lowg.data_valid    = g_gnc_inputs.has_new_lowg ? 1 : 0;
    g_gnc_inputs.has_new_lowg = false; // Reset immediately

    // High-G IMU (LSM6DSV32X - 400 Hz)
    nav_U.nav_in.imu_highg.accel_mps2[0] = g_gnc_inputs.accel_highg_mps2[0];
    nav_U.nav_in.imu_highg.accel_mps2[1] = g_gnc_inputs.accel_highg_mps2[1];
    nav_U.nav_in.imu_highg.accel_mps2[2] = g_gnc_inputs.accel_highg_mps2[2];
    nav_U.nav_in.imu_highg.timestamp_s   = current_time_s;
    nav_U.nav_in.imu_highg.data_valid    = g_gnc_inputs.has_new_highg ? 1 : 0;
    g_gnc_inputs.has_new_highg = false;

    // Barometer (WSEN-PADS - 66.7 Hz / every 6 ticks)
    nav_U.nav_in.baro.press_pa    = g_gnc_inputs.press_pa;
    nav_U.nav_in.baro.alt_msl_m   = g_gnc_inputs.alt_msl_m;
    nav_U.nav_in.baro.temp_C      = g_gnc_inputs.temp_baro_C;
    nav_U.nav_in.baro.timestamp_s = current_time_s;
    nav_U.nav_in.baro.data_valid  = g_gnc_inputs.has_new_baro ? 1 : 0;
    g_gnc_inputs.has_new_baro = false;

    // GNSS (MAX-M10S - 10 Hz / every 40 ticks)
    nav_U.nav_in.gnss.pos_lla[0]  = g_gnc_inputs.pos_lla[0];
    nav_U.nav_in.gnss.pos_lla[1]  = g_gnc_inputs.pos_lla[1];
    nav_U.nav_in.gnss.pos_lla[2]  = g_gnc_inputs.pos_lla[2];
    nav_U.nav_in.gnss.vel_ned[0]  = g_gnc_inputs.vel_ned[0];
    nav_U.nav_in.gnss.vel_ned[1]  = g_gnc_inputs.vel_ned[1];
    nav_U.nav_in.gnss.vel_ned[2]  = g_gnc_inputs.vel_ned[2];
    nav_U.nav_in.gnss.fix_type    = g_gnc_inputs.fix_type;
    nav_U.nav_in.gnss.num_sats    = g_gnc_inputs.num_sats;
    nav_U.nav_in.gnss.data_valid  = g_gnc_inputs.has_new_gnss ? 1 : 0;
    g_gnc_inputs.has_new_gnss = false;

    // rocket_state from PREVIOUS 400 Hz cycle breaks loop between nav and state_machine
    nav_U.nav_in.rocket_state = g_prev_rocket_state;
    nav_U.nav_in.nav_cmd = state_machine_Y.sm_out.nav_cmd;

    /* =========================================================================
     * STEP 2: nav_step()
     * ========================================================================= */
    nav_step();

    /* =========================================================================
     * STEP 3: Populate state_machine_U with nav_Y and telemetry_cmd
     * ========================================================================= */
    state_machine_U.sm_in.pos_ned[0]     = nav_Y.nav_out.pos_ned[0];
    state_machine_U.sm_in.pos_ned[1]     = nav_Y.nav_out.pos_ned[1];
    state_machine_U.sm_in.pos_ned[2]     = nav_Y.nav_out.pos_ned[2];
    state_machine_U.sm_in.vel_ned[0]     = nav_Y.nav_out.vel_ned[0];
    state_machine_U.sm_in.vel_ned[1]     = nav_Y.nav_out.vel_ned[1];
    state_machine_U.sm_in.vel_ned[2]     = nav_Y.nav_out.vel_ned[2];
    state_machine_U.sm_in.accel_body[0]  = nav_Y.nav_out.accel_body[0];
    state_machine_U.sm_in.accel_body[1]  = nav_Y.nav_out.accel_body[1];
    state_machine_U.sm_in.accel_body[2]  = nav_Y.nav_out.accel_body[2];
    state_machine_U.sm_in.gyro_body[0]   = nav_Y.nav_out.gyro_body[0];
    state_machine_U.sm_in.gyro_body[1]   = nav_Y.nav_out.gyro_body[1];
    state_machine_U.sm_in.gyro_body[2]   = nav_Y.nav_out.gyro_body[2];
    state_machine_U.sm_in.alt_agl_m      = nav_Y.nav_out.alt_agl_m;
    state_machine_U.sm_in.gnss_age_s     = nav_Y.nav_out.gnss_age_s;
    state_machine_U.sm_in.nav_valid      = nav_Y.nav_out.nav_valid;
    state_machine_U.sm_in.timestamp_s    = current_time_s;

    state_machine_U.sm_in.telemetry_cmd.cmd_id    = g_gnc_tel_cmd.cmd_id;
    state_machine_U.sm_in.telemetry_cmd.cmd_param = g_gnc_tel_cmd.cmd_param;
    state_machine_U.sm_in.telemetry_cmd.cmd_valid = g_gnc_tel_cmd.cmd_valid;
    g_gnc_tel_cmd.cmd_valid = 0; // Consume command after filling

    /* =========================================================================
     * STEP 4: state_machine_step()
     * ========================================================================= */
    state_machine_step();

    // Store state for NEXT cycle's nav_U
    g_prev_rocket_state = state_machine_Y.sm_out.rocket_state;

    /* =========================================================================
     * EVERY 8 TICKS (50 Hz): Step 5, 6, 7 (Guidance & Control)
     * ========================================================================= */
    if ((g_gnc_step_counter % 8) == 0) {
        /* Step 5: Complete atomic copy of nav_Y & state_machine_Y from SAME cycle */
        gc_U.gc_in.pos_ned[0]    = nav_Y.nav_out.pos_ned[0];
        gc_U.gc_in.pos_ned[1]    = nav_Y.nav_out.pos_ned[1];
        gc_U.gc_in.pos_ned[2]    = nav_Y.nav_out.pos_ned[2];
        gc_U.gc_in.vel_ned[0]    = nav_Y.nav_out.vel_ned[0];
        gc_U.gc_in.vel_ned[1]    = nav_Y.nav_out.vel_ned[1];
        gc_U.gc_in.vel_ned[2]    = nav_Y.nav_out.vel_ned[2];
        gc_U.gc_in.accel_ned[0]  = nav_Y.nav_out.accel_ned[0];
        gc_U.gc_in.accel_ned[1]  = nav_Y.nav_out.accel_ned[1];
        gc_U.gc_in.accel_ned[2]  = nav_Y.nav_out.accel_ned[2];
        gc_U.gc_in.accel_body[0] = nav_Y.nav_out.accel_body[0];
        gc_U.gc_in.accel_body[1] = nav_Y.nav_out.accel_body[1];
        gc_U.gc_in.accel_body[2] = nav_Y.nav_out.accel_body[2];
        gc_U.gc_in.alt_agl_m     = nav_Y.nav_out.alt_agl_m;
        gc_U.gc_in.gnss_age_s    = nav_Y.nav_out.gnss_age_s;
        gc_U.gc_in.nav_valid     = nav_Y.nav_out.nav_valid;
        gc_U.gc_in.timestamp_s   = current_time_s;
        gc_U.gc_in.rocket_state  = state_machine_Y.sm_out.rocket_state;
        gc_U.gc_in.telemetry_cmd = state_machine_U.sm_in.telemetry_cmd;

        /* Step 6: gc_step() */
        gc_step();

        /* Step 7: Process outputs for actuators */
        gnc_app_actuate_outputs();
    }
}

int32_t gnc_app_get_rocket_state(void) {
    return state_machine_Y.sm_out.rocket_state;
}

bool gnc_app_set_nav_tun(float rail_elev_deg, float rail_azim_deg) {
    int32_t state = gnc_app_get_rocket_state();
    if (state != 0 && state != 1) { // Only READY (0) or MAINTENANCE (1)
        return false;
    }
    nav_tun.rail_elev_deg = rail_elev_deg;
    nav_tun.rail_azim_deg = rail_azim_deg;
    return true;
}

bool gnc_app_set_sm_tun(float launch_accel_g_thr) {
    int32_t state = gnc_app_get_rocket_state();
    if (state != 0 && state != 1) {
        return false;
    }
    sm_tun.launch_accel_g_thr = launch_accel_g_thr;
    return true;
}

bool gnc_app_set_gc_tun(float apogee_target_agl_m, float min_ctrl_alt_agl_m, float main_deploy_alt_agl_m, float drogue_delay_s) {
    int32_t state = gnc_app_get_rocket_state();
    if (state != 0 && state != 1) {
        return false;
    }
    gc_tun.apogee_target_agl_m = apogee_target_agl_m;
    gc_tun.min_ctrl_alt_agl_m = min_ctrl_alt_agl_m;
    gc_tun.main_deploy_alt_agl_m = main_deploy_alt_agl_m;
    gc_tun.drogue_delay_s = drogue_delay_s;
    return true;
}
