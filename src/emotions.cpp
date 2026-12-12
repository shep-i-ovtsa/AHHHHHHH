#include "emotions.hpp"
#include "robot.hpp"
#include "bad_apple.hpp"
#include <cmath>

/* ============================================================================
 *  Emotion table: one row per emotion.
 *  video = file on the SD card (copy your encoded videos to the card root with these names)
 *  prio  = higher priority emotions interrupt lower ones immediately;
 *          lower priority ones have to wait for the current one's min_dwell_ms.
 * ========================================================================== */
struct EmotionInfo {
    const char* name;
    const char* video;
    uint32_t    bg;          // background colour for the built-in fallback face
    int         prio;
    uint32_t    min_dwell_ms;
};

static const EmotionInfo INFO[(int)Emotion::COUNT] = {
    /* BOOT      */ {"BOOT",      "/usd/boot.txt",      0x00202020, 9,    0},
    /* IDLE      */ {"IDLE",      "/usd/idle.txt",      0x00303060, 1, 1500},
    /* HAPPY     */ {"HAPPY",     "/usd/happy.txt",     0x0000A040, 3, 1500},
    /* EXCITED   */ {"EXCITED",   "/usd/excited.txt",   0x00E0A000, 4, 1200},
    /* SURPRISED */ {"SURPRISED", "/usd/surprised.txt", 0x00C040C0, 5, 1200},
    /* ANGRY     */ {"ANGRY",     "/usd/angry.txt",     0x00B00000, 6, 1500},
    /* SLEEPY    */ {"SLEEPY",    "/usd/sleepy.txt",    0x00203070, 2, 1500},
    /* SAD       */ {"SAD",       "/usd/sad.txt",       0x00305080, 7, 1500},
    /* FOCUSED   */ {"FOCUSED",   "/usd/focused.txt",   0x00006080, 8,    0},
};

namespace emotions {

static volatile int g_requested = (int)Emotion::BOOT;   // what the state machine wants shown
static volatile int g_forced    = -1;                   // -1 = automatic
static bad_apple    g_player;

const char* name(Emotion e) { return INFO[(int)e].name; }
Emotion current()           { return (Emotion)g_requested; }
int  forced()               { return g_forced; }
void force(int e)           { g_forced = (e >= 0 && e < (int)Emotion::COUNT) ? e : -1; }
void cycle_force()          { force(g_forced + 1 >= (int)Emotion::COUNT ? -1 : g_forced + 1); }

/* ------------------------------------------------------------- inputs ----- */
struct Inputs {
    bool booting, disabled, autonomous;
    bool stalled, overheated, object_near, lift_high, driving;
    uint32_t idle_ms;
};

static Inputs sample() {
    Inputs in{};
    uint32_t now = pros::millis();
    in.booting    = !robot::ready;
    in.disabled   = pros::competition::is_disabled();
    in.autonomous = pros::competition::is_autonomous() && !in.disabled;

    int cmd = robot::drive_cmd;
    in.driving = cmd > 15;

    // stall: driver is pushing hard but the wheels aren't moving
    static uint32_t stall_since = 0;
    double rpm = std::fabs(robot::left_dt.get_actual_velocity(0)) + std::fabs(robot::right_dt.get_actual_velocity(0));
    if (!in.disabled && !in.autonomous && cmd > STALL_CMD_MIN && rpm < STALL_RPM_MAX * 2) {
        if (!stall_since) stall_since = now;
    } else stall_since = 0;
    in.stalled = stall_since && (now - stall_since > STALL_TIME_MS);

    double temp = std::fmax(std::fmax(robot::left_dt.get_temperature(0), robot::left_dt.get_temperature(1)),
                            std::fmax(robot::right_dt.get_temperature(0), robot::right_dt.get_temperature(1)));
    in.overheated = (temp < 200) && temp >= OVERHEAT_TEMP_C;   // (error value is huge, ignore it)

    // PROS_ERR (INT_MAX) is returned when a sensor is unplugged - never treat that as a real reading
    int32_t prox = robot::color_sensor.get_proximity();
    in.object_near = (prox != PROS_ERR) && prox > OBJECT_PROXIMITY_MIN;
    int32_t lp = robot::lift_enc.get_position();
    in.lift_high   = (lp != PROS_ERR) && lp > LIFT_RAISED_CDEG;
    in.idle_ms     = now - robot::last_input_ms;
    return in;
}

/* ------------------------------------------------------ state machine ----- */
// Picks the emotion the robot "wants" right now, ignoring dwell/priority rules.
static Emotion desired(const Inputs& in) {
    if (in.booting)    return Emotion::BOOT;
    if (in.disabled)   return robot::was_enabled ? Emotion::SAD : Emotion::IDLE;
    if (in.autonomous) return Emotion::FOCUSED;
    if (in.stalled || in.overheated) return Emotion::ANGRY;
    if (in.object_near)              return Emotion::SURPRISED;
    if (in.lift_high || robot::drive_cmd > 200) return Emotion::EXCITED;
    if (in.driving)                  return Emotion::HAPPY;
    if (in.idle_ms > SLEEP_AFTER_MS) return Emotion::SLEEPY;
    return Emotion::IDLE;
}

static void decision_task(void*) {
    Emotion cur = Emotion::BOOT;
    uint32_t entered = pros::millis();
    while (true) {
        uint32_t now = pros::millis();
        Inputs in = sample();
        if (!in.disabled) robot::was_enabled = true;

        Emotion want = (g_forced >= 0) ? (Emotion)g_forced : desired(in);
        if (want != cur) {
            bool higher = INFO[(int)want].prio > INFO[(int)cur].prio;
            bool waited = (now - entered) >= INFO[(int)cur].min_dwell_ms;
            if (g_forced >= 0 || higher || waited) {
                cur = want;
                entered = now;
                g_requested = (int)cur;
                g_player.stop();          // tell the video task to switch (request is set BEFORE stop)
            }
        }
        pros::delay(50);
    }
}

/* ----------------------------------------------------- fallback faces ----- */
#if USE_EMOTION_VIDEO && USE_FALLBACK_FACES
static void draw_fallback(Emotion e) {
    const EmotionInfo& info = INFO[(int)e];
    pros::screen::set_pen(info.bg);
    pros::screen::fill_rect(0, 0, 479, 239);
    pros::screen::set_pen(0x00FFFFFF);
    // eyes
    int ey = 90, r = 28;
    if (e == Emotion::SLEEPY || e == Emotion::BOOT) {            // closed eyes
        pros::screen::fill_rect(120 - r, ey, 120 + r, ey + 6);
        pros::screen::fill_rect(360 - r, ey, 360 + r, ey + 6);
    } else {
        if (e == Emotion::SURPRISED) r = 40;
        pros::screen::fill_circle(120, ey, r);
        pros::screen::fill_circle(360, ey, r);
        pros::screen::set_pen(0x00000000);
        pros::screen::fill_circle(120, ey, r / 3);
        pros::screen::fill_circle(360, ey, r / 3);
        if (e == Emotion::ANGRY || e == Emotion::FOCUSED) {      // angry brows
            pros::screen::set_pen(info.bg);
            for (int i = 0; i < 6; i++) {
                pros::screen::draw_line(80, ey - 50 + i, 160, ey - 20 + i);
                pros::screen::draw_line(400, ey - 50 + i, 320, ey - 20 + i);
            }
        }
    }
    // mouth
    pros::screen::set_pen(0x00FFFFFF);
    switch (e) {
        case Emotion::HAPPY: case Emotion::EXCITED:               // smile
            for (int i = 0; i < 5; i++) {
                pros::screen::draw_line(180, 170 + i, 240, 200 + i);
                pros::screen::draw_line(240, 200 + i, 300, 170 + i);
            }
            break;
        case Emotion::SAD: case Emotion::ANGRY:                   // frown
            for (int i = 0; i < 5; i++) {
                pros::screen::draw_line(180, 200 + i, 240, 170 + i);
                pros::screen::draw_line(240, 170 + i, 300, 200 + i);
            }
            break;
        case Emotion::SURPRISED:
            pros::screen::fill_circle(240, 185, 20);
            break;
        default:
            pros::screen::fill_rect(190, 185, 290, 191);
    }
    pros::screen::set_pen(0x00FFFFFF);
    pros::screen::set_eraser(info.bg);
    pros::screen::print(pros::E_TEXT_MEDIUM_CENTER, 11, "%s", info.name);
}
#endif

/* ----------------------------------------------------------- video task -- */
static void video_task(void*) {
    int shown = -1;
    while (true) {
        int want = g_requested;
        const EmotionInfo& info = INFO[want];
#if USE_EMOTION_VIDEO
        if (want != shown) {                 // new emotion: clear the screen once
            pros::screen::set_pen(0x00000000);
            pros::screen::fill_rect(0, 0, 479, 239);
            shown = want;
        }
        bool ok = pros::usd::is_installed() && g_player.play_file(info.video);
        if (ok) continue;   // video ended on its own (loop it) or was interrupted (start the new one)
#if USE_FALLBACK_FACES
        draw_fallback((Emotion)want);
#endif
        while (g_requested == want) pros::delay(30); // nothing to play: wait for a change
#else
        while (g_requested == want) pros::delay(100);
#endif
    }
}

void start() {
    static bool started = false;
    if (started) return;
    started = true;
#if USE_EMOTION_VIDEO
    // VERY IMPORTANT (from the original player): the video task needs a BIG stack or it runs out of memory.
    static pros::Task video(video_task, nullptr, TASK_PRIORITY_DEFAULT, 32384, "EmotionVideo");
#endif
    static pros::Task decide(decision_task, nullptr, TASK_PRIORITY_DEFAULT, TASK_STACK_DEPTH_DEFAULT, "EmotionFSM");
}

} // namespace emotions
