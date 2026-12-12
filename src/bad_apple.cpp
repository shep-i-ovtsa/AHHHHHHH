#include "bad_apple.hpp"
#include <array>
#include <string>
#include "pros/screen.hpp"
#include <fstream>

// Plays one video file. Returns false if the file can't be opened or has a bad header.
bool bad_apple::link(const std::string& file_path){
    std::ifstream file(file_path);
    if (!file.is_open()) return false;

    std::string line;
    if (!std::getline(file, line)) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();   // windows line endings
    if (!parseHeader(line)) return false;

    std::getline(file, line); // metadata line

    while (!stop_flag && std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        uint32_t frame_start = pros::millis();
        paintFrame(line);
        if (stop_flag) break;
        uint32_t elapsed = pros::millis() - frame_start;
        int budget = frame_time / speed;
        if ((int)elapsed < budget)
            pros::delay(budget - elapsed);
        else
            pros::delay(1);   // always yield so other tasks get CPU
    }
    file.close();
    return true;
}

bool bad_apple::play_file(const std::string& file_path){
    path = file_path;
    stop_flag = false;
    ended = false;
    bool ok = link(path);
    end();
    return ok;
}

void bad_apple::play(void *param){
    bad_apple* self = static_cast<bad_apple*>(param);
    self -> link(self -> path);
    self -> end();
}
