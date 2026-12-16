#pragma once
#include "Beat.hpp"
#include "Core.hpp"

namespace yfad {
    enum class Mode : uint8_t { Cube, Ship, Ball, Ufo, Wave, Count };
    constexpr int kModeCount = static_cast<int>(Mode::Count);
    enum class Difficulty : uint8_t {
        Easy, Normal, Hard, Harder, Insane, EasyDemon, MediumDemon, HardDemon, InsaneDemon, ExtremeDemon, Count
    };
    constexpr int kDifficultyCount = static_cast<int>(Difficulty::Count);
    constexpr std::array<char const*, kDifficultyCount> kDifficultyNames {
        "Easy", "Normal", "Hard", "Harder", "Insane", "Easy Demon", "Medium Demon", "Hard Demon", "Insane Demon", "Extreme Demon"
    };

    struct BuildConfig {
        uint64_t seed = 1;
        int seconds = 60;
        Difficulty difficulty = Difficulty::Normal;
        std::array<bool, kModeCount> modes {true, true, true, true, true};  // the cube is always used
        bool speedChanges = true;
        BeatMap beat;  // the clicks follow it; times count from the start of the level
    };

    /// A block, spike, portal, pad or orb. Coordinates count from the ground.
    struct BuildObject {
        int id = 0;
        float x = 0, y = 0;
        bool flipY = false, flipX = false;
    };

    /// The button changes at the first physics step at or after x.
    struct BuildInput { float x; bool down; };

    struct BuildResult {
        std::vector<BuildObject> objects;
        std::vector<BuildInput> solution;  // one way to finish the level
        float endX = 0, seconds = 0;
        int sections = 0;
        int clicks = 0;                    // in cube and ball parts
        float window = 0;                  // average time a click may be off, in seconds
        float offBeat = 0;                 // average distance from a click to a quarter beat, in seconds
        bool verified = false;             // the solution was played through in the simulator
    };

    /// Physics of the game at its 240 steps per second, measured in 2.2091.
    /// Stricter than the game: touching the side of a block by any amount counts as a crash.
    class Simulator {
    public:
        struct State {
            double x = 0, y = 15, v = 0;
            Mode mode = Mode::Cube;
            int speed = 0;          // 0 = normal, up to 3 = 4x
            bool flipped = false, ground = true, dead = false, down = false;
            float usedPad = -1;
            std::array<float, 4> usedOrbs {-1, -1, -1, -1};
        };
        explicit Simulator(std::vector<BuildObject> const& objects);
        void step(State& s, bool down) const;
        static double stepX(int speed);
    private:
        struct Shape { float x, y, hw, hh; int id; bool flipX, flipY; };
        std::vector<std::vector<Shape>> m_columns;  // per block of 30 units
        int m_first = 0;
    };

    constexpr float kFlyHeight = 300, kBallHeight = 240;

    class LevelBuilder {
    public:
        static BuildResult build(BuildConfig const& config);
    };
}
