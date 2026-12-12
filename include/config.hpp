#pragma once
/* =============================================================================
 *  config.hpp  -  EVERYTHING you might need to change at the field lives here.
 * ============================================================================= */

/* ---------------------------- FEATURE SWITCHES ------------------------------ */
// LimeLib (odometry / MCL / distance sensors / chassis motions).
// 0 = completely compiled out, no devices touched, no tasks started.  <-- leave 0 for now
#define USE_LIMELIB          0
// Only matters when USE_LIMELIB = 1.  0 = odometry only, 1 = full MCL with distance sensors.
#define USE_LIMELIB_MCL      0

// Emotion videos on the brain screen (needs SD card).  0 = no videos, no brain-screen drawing.
#define USE_EMOTION_VIDEO    1
// If a video file is missing / no SD card, draw a simple built-in face instead.
#define USE_FALLBACK_FACES   1

// Autonomous: 0 = do nothing, 1 = drive straight forward AUTON_DRIVE_INCHES (simple "mobility" auton)
#define AUTON_ROUTINE        1
#define AUTON_DRIVE_INCHES   20.0

/* ------------------------------- PORTS -------------------------------------- */
// Negative port = motor reversed.  If the robot drives backwards / spins in circles, flip signs here.
#define DRIVE_LEFT_PORTS     -9, -10
#define DRIVE_RIGHT_PORTS     1,   2
#define LIFT_PORTS            3,  -4     // !! if the two lift motors fight each other (grind/stall), flip ONE sign
#define LIFT_ENCODER_PORT     19         // V5 Rotation sensor. Use -19 if it counts the wrong way
#define CLAW_PORT             8
#define INTAKE_PORT           7
#define TOGGLE_PORT           11         // small (5.5W) motor
#define COLOR_SENSOR_PORT     12         // V5 Optical sensor
#define IMU_PORT              20
#define PNEUMATIC_PORT       'A'         // ADI three-wire port A: lifts intake + pushes claw back
#define PNEUMATIC_START_EXTENDED 0       // 1 if it should start extended
#define PNEUMATIC_EXTENDED_IS_LOW 0      // set 1 if the piston moves the wrong way (inverts the output)

/* ------------------------------ DRIVETRAIN ---------------------------------- */
#define DRIVE_GEARS           pros::v5::MotorGears::green   // red / green / blue cartridge in the drive motors
#define WHEEL_DIAMETER_IN     3.25       // 2.75 / 3.25 / 4.0
#define MOTOR_TO_WHEEL_RATIO  1.0        // wheel revs per motor rev (1.0 = direct, 0.75 = 36:48, etc.)
#define JOY_DEADBAND          5

/* ---------------------------- MECHANISM TUNING ------------------------------ */
#define INTAKE_SPEED          127
#define CLAW_SPEED            90         // voltage while a button is held (hold-brake when released)
#define CLAW_CLOSE_DIR        1          // +1 or -1: which way the motor spins to CLOSE the claw
#define LIFT_SPEED            127
#define LIFT_LIMITS_ENABLED   0          // 1 = soft limits using the rotation sensor (set the two values below first!)
#define LIFT_MIN_CDEG         0          // centidegrees (sensor is zeroed at boot, lift must start at the bottom)
#define LIFT_MAX_CDEG         90000
#define LIFT_RAISED_CDEG      20000      // above this the robot looks "excited"
#define TOGGLE_TRAVEL_DEG     180        // how far the toggle motor turns each press (X button)
#define TOGGLE_SPEED          100        // rpm
#define OPTICAL_LED_PWM       100        // 0-100
#define OBJECT_PROXIMITY_MIN  150        // optical proximity (0-255) above this = "object seen"

/* --------------------------- EMOTION STATE MACHINE -------------------------- */
#define SLEEP_AFTER_MS        10000      // no controller input for this long -> sleepy
#define STALL_CMD_MIN         50         // drive command above this ...
#define STALL_RPM_MAX         8.0        // ... while wheels turn slower than this ...
#define STALL_TIME_MS         900        // ... for this long = stalled/pushing -> angry
#define OVERHEAT_TEMP_C       55         // drive motor temp that makes the robot angry

/* ------------------------- LIMELIB (only if enabled) ------------------------ */
// Distance sensor ports + poses are PLACEHOLDERS. Fix them in limelib_setup.hpp before turning MCL on.
