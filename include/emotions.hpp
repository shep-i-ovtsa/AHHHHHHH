#pragma once
#include "main.h"
#include <cstdint>

/* Robot "emotions": a small state machine that decides which video plays on the brain. */
enum class Emotion : uint8_t {
    BOOT = 0,   // starting up / IMU calibrating
    IDLE,       // enabled, doing nothing
    HAPPY,      // driving around normally
    EXCITED,    // lift raised / driving hard
    SURPRISED,  // optical sensor sees an object
    ANGRY,      // stalled against something or motors overheating
    SLEEPY,     // no driver input for a while
    SAD,        // disabled after having been enabled (match over / DQ)
    FOCUSED,    // autonomous
    COUNT
};

namespace emotions {
    void start();                       // call once from initialize()
    Emotion current();
    const char* name(Emotion e);
    void force(int emotion_or_minus1);  // -1 = automatic, otherwise lock to that emotion (debug / pit demo)
    int  forced();
    void cycle_force();                 // auto -> BOOT..FOCUSED -> auto (bound to Y on the controller)
}
