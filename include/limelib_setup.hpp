#pragma once
/* =============================================================================
 *  LimeLib wiring (odometry / MCL / chassis motions).
 *  Only compiled when USE_LIMELIB = 1 in config.hpp.  UNTESTED on this robot -
 *  fill in the distance sensor ports/poses below before enabling USE_LIMELIB_MCL.
 * ============================================================================= */
#include "config.hpp"

#if USE_LIMELIB
#include "robot.hpp"
#include "limelib/limelib.hpp"
#include <memory>
#include <vector>

namespace ll {

// Odometry from the drivetrain's built-in encoders + IMU (no tracking wheels needed)
inline limelib::TrackingWheel driveTW(&robot::left_dt, &robot::right_dt, WHEEL_DIAMETER_IN, MOTOR_TO_WHEEL_RATIO);

#if USE_LIMELIB_MCL
// ---- PLACEHOLDER PORTS: change to where your distance sensors are actually plugged in ----
inline pros::Distance frontDS(5), backDS(6), leftDS(13), rightDS(14);
// Pose2D(x fwd+, y right+, theta clockwise degrees) relative to robot centre, inches
inline std::vector<limelib::MCLDistance> mclSensors = {
    {rightDS, limelib::Pose2D( 4.25, -2.25,  90)},
    {leftDS,  limelib::Pose2D(-4.25, -2.25, 270)},
    {frontDS, limelib::Pose2D( 4.5,   3.0,    0)},
    {backDS,  limelib::Pose2D(-3.5,  -5.5,  180)},
};
inline std::vector<std::shared_ptr<limelib::Object2D>> obstacles = {};
inline limelib::Field2D field(144.0f, 144.0f, obstacles);
inline limelib::MCL locator(&driveTW, nullptr, robot::imu, mclSensors, field,
                            200,    // particles
                            0.1,    // translation noise
                            false,  // debug display
                            5);     // update interval
#else
inline limelib::Odometry locator(&driveTW, nullptr, robot::imu);
#endif

inline limelib::PID linearPID(3, 0.0, 2);
inline limelib::PID angularPID(0.9, 0.0, 1);
inline limelib::Chassis chassis(locator, robot::left_dt, robot::right_dt, linearPID, angularPID);

inline void init()  { chassis.calibrate(); }

// Put LimeLib autonomous moves here. Example: start at (0,0) facing 0 and drive forward 24".
inline void auton() {
    chassis.setPose(0, 0, 0);
    chassis.moveToPoint(0, 24, 3000);
    chassis.waitUntilDone();
}

} // namespace ll
#endif
