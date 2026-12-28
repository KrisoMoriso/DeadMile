#include "renderer.h"
#include <android/trace.h>
#include <chrono>
#include <jni.h>

using namespace mile;
namespace {
Game game;
jlong last = 0;
double accumulator = 0;
Metrics metrics;
#ifndef NDEBUG
using Clock = std::chrono::steady_clock;
void measure(Clock::time_point start, Clock::time_point split, double dt) {
    static double elapsed = 0, sim = 0, submit = 0;
    static int frames = 0;
    elapsed += dt;
    sim += std::chrono::duration<double, std::milli>(split - start).count();
    submit += std::chrono::duration<double, std::milli>(Clock::now() - split).count();
    frames++;
    if (elapsed >= .5) {
        metrics = {float(frames / elapsed), float(1000 * elapsed / frames), float(sim / frames),
                   float(submit / frames)};
        sim = elapsed = submit = 0;
        frames = 0;
    }
}
#endif
} // namespace
#define JNI(name) Java_me_krisomoriso_zombies_MainActivity_##name
extern "C" JNIEXPORT void JNICALL JNI(create)(JNIEnv *, jclass, jint best, jint bestWave,
                                              jint laneBest, jint laneWave, jint options) {
    initGraphics();
    if (game.laneMode) {
        std::swap(best, laneBest);
        std::swap(bestWave, laneWave);
    }
    game.best = std::max(game.best, best);
    game.bestWave = std::max(game.bestWave, bestWave);
    game.otherBest = std::max(game.otherBest, laneBest);
    game.otherWave = std::max(game.otherWave, laneWave);
    game.sound = options & 1;
    game.effects = options & 2;
    game.fps = options & 64 ? 120 : options & 4 ? 30 : 60;
    last = 0;
}
extern "C" JNIEXPORT jlong JNICALL JNI(frame)(JNIEnv *, jclass, jlong now, jint w, jint h,
                                              jint input, jfloat x, jfloat y, jfloat drag) {
    auto &g = game;
    g.height = 360.f * h / w;
    if (input == 1)
        g.tap(x, y);
    if (input == 2) {
        if (g.screen == Screen::Settings)
            g.screen = g.previous;
        else if (g.screen == Screen::Play)
            g.screen = Screen::Pause;
        else
            g.screen = Screen::Home;
    }
    if (input == 3 && g.screen == Screen::Play)
        g.screen = Screen::Pause;
    g.drag(drag);
    double dt = last && now > last ? (now - last) * 1.e-9 : 0;
    g.cues = 0;
#ifndef NDEBUG
    auto start = Clock::now();
    ATrace_beginSection("Mile simulation");
#endif
    if (g.screen == Screen::Play) {
        // Allow for display timestamp jitter around an exact simulation tick.
        if (!last)
            accumulator = .001;
        accumulator += std::min(dt, .1);
        while (accumulator >= 1. / 60) {
            g.update();
            accumulator -= 1. / 60;
        }
    }
    if (g.screen != Screen::Play) {
        last = 0;
        accumulator = 0;
    } else
        last = now;
#ifndef NDEBUG
    ATrace_endSection();
    auto split = Clock::now();
    ATrace_beginSection("Mile GL submission");
#endif
    draw(g, w, h, metrics, g.fps == 120 ? float(accumulator * 60) : 0.f);
#ifndef NDEBUG
    ATrace_endSection();
    if (last && dt > 0)
        measure(start, split, dt);
#endif
    // Score occupies the top 32 bits, wave the next 16, then cues and flags.
    return (jlong(g.best) << 32) | (jlong(std::min(g.bestWave, 65535)) << 16) | (g.cues << 8) |
           (g.laneMode ? 32 : 0) | (g.screen == Screen::Home ? 16 : 0) |
           (g.screen == Screen::Play ? 8 : 0) | g.frameFlags() | (g.effects ? 2 : 0) |
           int(g.sound);
}
