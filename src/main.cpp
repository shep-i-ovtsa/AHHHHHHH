#include "main.h"
#include "config.hpp"
#include "robot.hpp"
#include "emotions.hpp"
#if USE_LIMELIB
#include "limelib_setup.hpp"
#endif

/* Runs once at power-on. Starts the emotion tasks first so the BOOT video plays while the IMU calibrates. */
void initialize() {
    emotions::start();
    robot::init();
#if USE_LIMELIB
    ll::init();
#endif
}

void disabled() {
    robot::stop_all();
}

void competition_initialize() {}

void autonomous() {
    robot::was_enabled = true;
#if USE_LIMELIB
    ll::auton();
#elif AUTON_ROUTINE == 1
    robot::drive_straight(AUTON_DRIVE_INCHES, 4000);
#endif
    robot::stop_all();
}

void opcontrol() {
    robot::was_enabled = true;
    while (true) {
        robot::driver_tick();
        pros::delay(10);
    }
}
