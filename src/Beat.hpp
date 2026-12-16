#pragma once
#include <cstddef>
#include <vector>

namespace yfad {
    /// The beats of a song. Times are in seconds from the start of the song.
    struct BeatMap {
        double offset = 0;              // the first beat of a bar
        double period = 60.0 / 128;     // one beat; four beats are a bar
        float confidence = 0;           // 0 = no song or no steady beat, 1 = a metronome
        std::vector<float> energy;      // loudness of every bar, from 0 to 1 within the song
        bool found() const { return confidence >= 0.2f; }
        double bpm() const { return 60 / period; }
    };

    constexpr int kBeatRate = 11025;
    /// Finds the tempo of mono samples at kBeatRate. Meant for music with a constant tempo.
    BeatMap findBeat(float const* samples, size_t count);
}
