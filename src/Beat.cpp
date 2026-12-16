#include "Beat.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>

namespace yfad {
namespace {
    using Complex = std::complex<float>;
    constexpr int kWindow = 512, kHop = 64, kBins = kWindow / 2;

    void fft(std::array<Complex, kWindow>& a) {
        for (int i = 1, j = 0; i < kWindow; ++i) {
            int bit = kWindow >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap(a[i], a[j]);
        }
        static auto const roots = [] {
            std::array<Complex, kWindow / 2> r;
            for (int i = 0; i < kWindow / 2; ++i) r[i] = std::polar(1.f, -2 * std::numbers::pi_v<float> * i / kWindow);
            return r;
        }();
        for (int size = 2; size <= kWindow; size <<= 1) {
            for (int i = 0; i < kWindow; i += size) for (int k = 0; k < size / 2; ++k) {
                auto u = a[i + k], v = a[i + k + size / 2] * roots[k * (kWindow / size)];
                a[i + k] = u + v;
                a[i + k + size / 2] = u - v;
            }
        }
    }
}

    BeatMap findBeat(float const* samples, size_t count) {
        BeatMap map;
        if (count < kBeatRate * 8) return map;
        int frames = static_cast<int>((count - kWindow) / kHop);
        // How much louder every moment is than the one before it, over all frequencies
        std::vector<float> onset(frames), bass(frames), power(frames);
        std::array<std::array<float, kBins>, 3> history {};
        std::array<Complex, kWindow> buffer;
        for (int f = 0; f < frames; ++f) {
            for (int i = 0; i < kWindow; ++i) {
                float hann = 0.5f - 0.5f * std::cos(2 * std::numbers::pi_v<float> * i / kWindow);
                buffer[i] = samples[static_cast<size_t>(f) * kHop + i] * hann;
            }
            fft(buffer);
            auto& now = history[f % 3];
            auto const& before = history[(f + 1) % 3];  // two frames ago
            for (int b = 0; b < kBins; ++b) {
                float size = std::abs(buffer[b]);
                now[b] = std::log1p(size * 400 / kWindow);
                power[f] += size * size;
                if (f < 2) continue;
                float rise = std::max(0.f, now[b] - before[b]);
                onset[f] += rise;
                if (b < 8) bass[f] += rise;
            }
        }
        // Compared with the half second around it, so loud parts do not count more than quiet ones
        int half = kBeatRate / kHop / 4;
        std::vector<double> sum(frames + 1);
        for (int f = 0; f < frames; ++f) sum[f + 1] = sum[f] + onset[f];
        double total = 0;
        std::vector<float> peaks(frames);
        for (int f = 0; f < frames; ++f) {
            int a = std::max(0, f - half), b = std::min(frames, f + half);
            peaks[f] = std::max(0.f, onset[f] - static_cast<float>((sum[b] - sum[a]) / (b - a)));
            total += peaks[f];
        }
        if (total <= 0) return map;

        // A peak is seen when the sound fills a part of the window.
        constexpr double bias = 0.030;
        auto time = [](int f) { return static_cast<double>(f) * kHop / kBeatRate + bias; };
        auto wave = [&](double frequency) {
            std::complex<double> turn = std::polar(1.0, -2 * std::numbers::pi * frequency * kHop / kBeatRate), at = std::polar(1.0, -2 * std::numbers::pi * frequency * bias), out;
            for (int f = 0; f < frames; ++f) out += at * static_cast<double>(peaks[f]), at *= turn;
            return out / total;
        };
        auto score = [&](double f) { return std::abs(wave(f)) + 0.7 * std::abs(wave(2 * f)) + 0.4 * std::abs(wave(4 * f)); };
        double seconds = static_cast<double>(count) / kBeatRate, step = 0.15 / seconds, best = 0, frequency = 2;
        for (double f = 1.5; f < 3.4; f += step) {
            double s = score(f);
            if (s > best) best = s, frequency = f;
        }
        for (double d = step / 2; d > 1e-5; d /= 2) {
            for (double f : {frequency - d, frequency + d}) {
                double s = score(f);
                if (s > best) best = s, frequency = f;
            }
        }
        // Nearly all electronic music has a whole number of beats per minute.
        double whole = std::round(frequency * 60) / 60;
        if (std::abs(whole - frequency) * seconds < 0.2 && score(whole) > best * 0.9) frequency = whole;
        map.period = 1 / frequency;
        map.confidence = static_cast<float>(std::min(1.0, score(frequency) / 1.4));

        // Where the beats are: the moment in a beat with the most and the deepest attacks
        constexpr int slots = 96;
        std::array<double, slots> all {}, low {};
        for (int f = 0; f < frames; ++f) {
            double phase = time(f) * frequency;
            int slot = static_cast<int>((phase - std::floor(phase)) * slots) % slots;
            all[slot] += peaks[f];
            low[slot] += bass[f];
        }
        double lowTotal = 1e-9, most = -1;
        for (double v : low) lowTotal += v;
        int at = 0;
        auto around = [&](std::array<double, slots> const& v, int s) {
            double out = 0;
            for (int d = -3; d <= 3; ++d) out += v[(s + d + slots) % slots] * (4 - std::abs(d));
            return out;
        };
        for (int s = 0; s < slots; ++s) {
            double v = around(all, s) / total + 0.6 * around(low, s) / lowTotal;
            if (v > most) most = v, at = s;
        }
        double first = (at + 0.5) / slots * map.period;

        // Where the bars are: new sounds start on the first beat of one.
        int beats = static_cast<int>((seconds - first) / map.period);
        auto mean = [&](std::vector<float> const& v, double from, double to) {
            int a = std::clamp(static_cast<int>((from - bias) * kBeatRate / kHop), 0, frames - 1);
            int b = std::clamp(static_cast<int>((to - bias) * kBeatRate / kHop), a + 1, frames);
            double out = 0;
            for (int f = a; f < b; ++f) out += v[f];
            return out / (b - a);
        };
        std::array<double, 4> bar {};
        for (int b = 4; b + 4 < beats; ++b) {
            double t = first + b * map.period;
            double before = std::log(mean(power, t - 4 * map.period, t) + 1e-3), after = std::log(mean(power, t, t + 4 * map.period) + 1e-3);
            bar[b % 4] += std::abs(after - before);
        }
        map.offset = first + (std::max_element(bar.begin(), bar.end()) - bar.begin()) * map.period;

        float loudest = 1e-9f;
        for (double t = map.offset; t + 4 * map.period <= seconds; t += 4 * map.period) {
            map.energy.push_back(static_cast<float>(std::sqrt(mean(power, t, t + 4 * map.period))));
            loudest = std::max(loudest, map.energy.back());
        }
        for (auto& e : map.energy) e /= loudest;
        return map;
    }
}
