#include "robot.hpp"
#include "emotions.hpp"
#include <cmath>
#include <algorithm>

namespace robot {

pros::MotorGroup left_dt({DRIVE_LEFT_PORTS}, DRIVE_GEARS, pros::MotorUnits::degrees);
pros::MotorGroup right_dt({DRIVE_RIGHT_PORTS}, DRIVE_GEARS, pros::MotorUnits::degrees);
pros::MotorGroup lift({LIFT_PORTS}, pros::v5::MotorGears::red, pros::MotorUnits::degrees);   // change gearset if yours differs
pros::Motor claw(CLAW_PORT);
pros::Motor intake(INTAKE_PORT);
pros::Motor toggle_motor(TOGGLE_PORT);       // 5.5W motor: fixed gearing, so we don't set a gearset
pros::Optical color_sensor(COLOR_SENSOR_PORT);
pros::Rotation lift_enc(LIFT_ENCODER_PORT);
pros::Imu imu(IMU_PORT);
pros::adi::Pneumatics piston(PNEUMATIC_PORT, PNEUMATIC_START_EXTENDED, PNEUMATIC_EXTENDED_IS_LOW);
pros::Controller master(pros::E_CONTROLLER_MASTER);

volatile int      drive_cmd     = 0;
volatile uint32_t last_input_ms = 0;
volatile bool     ready         = false;
volatile bool     was_enabled   = false;

static bool   toggle_out = false;   // which way the toggle moves next
static double toggle_pos = 0;       // where we think the toggle is (degrees)

/* ------------------------------------------------------------------ init -- */
void init() {
    left_dt.set_brake_mode_all(pros::MotorBrake::brake);
    right_dt.set_brake_mode_all(pros::MotorBrake::brake);
    lift.set_brake_mode_all(pros::MotorBrake::hold);
    claw.set_brake_mode(pros::MotorBrake::hold);
    intake.set_brake_mode(pros::MotorBrake::coast);
    toggle_motor.set_brake_mode(pros::MotorBrake::hold);
    toggle_motor.set_encoder_units(pros::MotorUnits::degrees);
    toggle_motor.tare_position();
    toggle_pos = 0;

    left_dt.tare_position_all();
    right_dt.tare_position_all();
    lift_enc.reset_position();
    color_sensor.set_led_pwm(OPTICAL_LED_PWM);

    imu.reset();                         // start calibration (non-blocking)
    uint32_t t0 = pros::millis();
    while (imu.is_calibrating() && pros::millis() - t0 < 4000) pros::delay(20);

    last_input_ms = pros::millis();
    ready = true;
}

/* --------------------------------------------------------------- helpers -- */
static int deadband(int v) { return std::abs(v) < JOY_DEADBAND ? 0 : v; }
static double clampd(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
static double wrap180(double a) { while (a > 180) a -= 360; while (a <= -180) a += 360; return a; }

static double inches_to_deg(double in) {
    return in / (M_PI * WHEEL_DIAMETER_IN) * 360.0 / MOTOR_TO_WHEEL_RATIO;
}
static double drive_avg_deg() {
    return (left_dt.get_position() + right_dt.get_position()) / 2.0;
}

void stop_all() {
    left_dt.brake(); right_dt.brake();
    intake.move(0);
}

/* ------------------------------------------------------------ driver tick -- */
void driver_tick() {
    // ---- arcade drive: left stick Y = throttle, right stick X = turn ----
    int throttle = deadband(master.get_analog(ANALOG_LEFT_Y));
    int turn     = deadband(master.get_analog(ANALOG_RIGHT_X));
    left_dt.move(throttle + turn);
    right_dt.move(throttle - turn);
    drive_cmd = std::abs(throttle) + std::abs(turn);

    bool touched = (throttle != 0 || turn != 0);

    // ---- intake: L1 in, L2 out ----
    if (master.get_digital(DIGITAL_L1))      { intake.move(INTAKE_SPEED);  touched = true; }
    else if (master.get_digital(DIGITAL_L2)) { intake.move(-INTAKE_SPEED); touched = true; }
    else                                     { intake.move(0); }

    // ---- lift: R1 up, R2 down, otherwise holds position ----
    bool up = master.get_digital(DIGITAL_R1), down = master.get_digital(DIGITAL_R2);
#if LIFT_LIMITS_ENABLED
    int32_t lp = lift_enc.get_position();   // centidegrees
    if (lp != PROS_ERR) {   // sensor unplugged -> no limits rather than a stuck lift
        if (up   && lp >= LIFT_MAX_CDEG) up = false;
        if (down && lp <= LIFT_MIN_CDEG) down = false;
    }
#endif
    if (up && !down)      { lift.move(LIFT_SPEED);  touched = true; }
    else if (down && !up) { lift.move(-LIFT_SPEED); touched = true; }
    else                  { lift.brake(); }

    // ---- claw: A = close, B = open (hold button) ----
    if (master.get_digital(DIGITAL_A))      { claw.move(CLAW_SPEED * CLAW_CLOSE_DIR);  touched = true; }
    else if (master.get_digital(DIGITAL_B)) { claw.move(-CLAW_SPEED * CLAW_CLOSE_DIR); touched = true; }
    else                                    { claw.brake(); }

    // ---- toggle: X flips it back and forth ----
    if (master.get_digital_new_press(DIGITAL_X)) {
        toggle_out = !toggle_out;
        toggle_pos = toggle_out ? TOGGLE_TRAVEL_DEG : 0;
        toggle_motor.move_absolute(toggle_pos, TOGGLE_SPEED);
        touched = true;
    }

    // ---- UP: toggle the piston (intake up / claw back) ----
    if (master.get_digital_new_press(DIGITAL_UP)) {
        piston.toggle();
        touched = true;
    }

    // ---- Y: cycle a forced emotion (debug / pit demo): auto -> each emotion -> auto ----
    if (master.get_digital_new_press(DIGITAL_Y)) {
        emotions::cycle_force();
        touched = true;
    }

    if (touched) last_input_ms = pros::millis();
}

/* ------------------------------------------------------------------ auton -- */
void drive_straight(double inches, int timeout_ms, int max_speed) {
    double start_avg = drive_avg_deg();
    double target = inches_to_deg(inches);
    double hdg0 = imu.get_rotation();
    if (std::isinf(hdg0) || std::isnan(hdg0)) hdg0 = 0;
    uint32_t t0 = pros::millis(), settled = 0;

    while (pros::millis() - t0 < (uint32_t)timeout_ms) {
        double err_deg = target - (drive_avg_deg() - start_avg);
        double err_in  = err_deg * (M_PI * WHEEL_DIAMETER_IN) / 360.0 * MOTOR_TO_WHEEL_RATIO;

        double fwd = clampd(err_in * 8.0, -max_speed, max_speed);
        if (std::fabs(err_in) > 0.75 && std::fabs(fwd) < 20) fwd = (fwd < 0 ? -20 : 20);

        double h = imu.get_rotation();
        double herr = (std::isinf(h) || std::isnan(h)) ? 0 : (hdg0 - h);
        double t = clampd(herr * 2.0, -30, 30);   // keeps us pointed the same way

        left_dt.move((int)(fwd + t));
        right_dt.move((int)(fwd - t));

        if (std::fabs(err_in) < 0.75) { if (!settled) settled = pros::millis(); if (pros::millis() - settled > 150) break; }
        else settled = 0;
        pros::delay(10);
    }
    left_dt.brake(); right_dt.brake();
}

void turn_to_heading(double degrees, int timeout_ms, int max_speed) {
    uint32_t t0 = pros::millis(), settled = 0;
    double prev_err = 0;
    while (pros::millis() - t0 < (uint32_t)timeout_ms) {
        double h = imu.get_heading();
        if (std::isinf(h) || std::isnan(h)) break;   // IMU not ready - don't spin blindly
        double err = wrap180(degrees - h);           // + = need to turn clockwise
        double out = clampd(err * 1.6 + (err - prev_err) * 6.0, -max_speed, max_speed);
        if (std::fabs(err) > 1.5 && std::fabs(out) < 22) out = (out < 0 ? -22 : 22);
        prev_err = err;

        left_dt.move((int)out);
        right_dt.move((int)-out);

        if (std::fabs(err) < 1.5) { if (!settled) settled = pros::millis(); if (pros::millis() - settled > 150) break; }
        else settled = 0;
        pros::delay(10);
    }
    left_dt.brake(); right_dt.brake();
}

} // namespace robot
