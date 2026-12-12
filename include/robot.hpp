#pragma once
#include "main.h"
#include "config.hpp"
#include <cstdint>

namespace robot {
    extern pros::MotorGroup left_dt, right_dt, lift;
    extern pros::Motor claw, intake, toggle_motor;
    extern pros::Optical color_sensor;
    extern pros::Rotation lift_enc;
    extern pros::Imu imu;
    extern pros::adi::Pneumatics piston;   // lifts intake / pushes claw back
    extern pros::Controller master;

    // telemetry shared with the emotion task
    extern volatile int      drive_cmd;       // |throttle| + |turn| from the driver
    extern volatile uint32_t last_input_ms;   // last time the driver touched anything
    extern volatile bool     ready;           // false until init() finished (IMU calibrated)
    extern volatile bool     was_enabled;     // true once the robot has been enabled at least once

    void init();                              // brake modes, units, IMU calibration (blocking, ~3 s)
    void driver_tick();                       // one pass of all driver controls (call every 10-20 ms)

    // simple autonomous helpers (drivetrain encoders + IMU only)
    void drive_straight(double inches, int timeout_ms, int max_speed = 90);
    void turn_to_heading(double degrees, int timeout_ms, int max_speed = 90);
    void stop_all();
}
