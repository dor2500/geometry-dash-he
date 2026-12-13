#pragma once
#include <string>
#include <vector>

struct Plan {                                         // the route the generator had in mind; the test build plays it back
    struct Click { float x; };                        // cube and ball: tap when the player's centre reaches x
    struct Path { float x, y; };                      // ship and UFO: height to aim for
    struct Mode { float x; int mode; };               // 0 cube, 1 ship, 2 ball, 3 UFO
    std::vector<Click> clicks; std::vector<Path> path; std::vector<Mode> modes;
};
struct SongInfo { float bpm = 0, seconds = 0; std::vector<float> beats, strength, energy; };   // energy: 0..1 per beat

SongInfo analyseSong(const std::vector<float>& mono, int rate);
// difficulty: 0 easy .. 5 demon. Returns an uncompressed Geometry Dash level string.
std::string generateLevel(const SongInfo& song, int difficulty, unsigned seed, Plan* plan);
