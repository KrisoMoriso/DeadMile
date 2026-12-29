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
// Java stores six (score, wave, run coins) triples followed by six profile fields.
constexpr int profileSize = 24;
extern "C" JNIEXPORT void JNICALL JNI(snapshot)(JNIEnv *env, jclass, jintArray data,
                                                jlongArray totals) {
    const auto &s = game.total;
    jlong counters[] = {s.ticks, s.kills,  s.shots, s.hits,      s.damage,
                        s.coins, s.streak, s.chain, s.cleanWave, s.bossMask};
    env->SetLongArrayRegion(totals, 0, std::size(counters), counters);
    jint values[profileSize];
    int i = 0;
    for (const auto &r : game.records) {
        values[i++] = r.score;
        values[i++] = r.wave;
        values[i++] = r.coins;
    }
    values[18] = game.wallet;
    values[19] = game.owned;
    values[20] = game.color;
    values[21] = game.difficulty;
    values[22] = game.ownedWeapons;
    values[23] = game.weaponSkin;
    env->SetIntArrayRegion(data, 0, profileSize, values);
}
extern "C" JNIEXPORT void JNICALL JNI(create)(JNIEnv *env, jclass, jintArray data,
                                              jlongArray totals, jint options) {
    jlong c[10];
    env->GetLongArrayRegion(totals, 0, std::size(c), c);
    game.total = {c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9]};
    initGraphics();
    if (!game.serial)
        game.seed = uint32_t(std::chrono::steady_clock::now().time_since_epoch().count()) | 1u;
    jint values[profileSize];
    env->GetIntArrayRegion(data, 0, profileSize, values);
    for (int i = 0; i < 6; ++i)
        game.records[i] = {values[3 * i], values[3 * i + 1], values[3 * i + 2]};
    game.wallet = values[18];
    game.owned = values[19] | 1;
    game.color = std::clamp(values[20], 0, int(suits.size()) - 1);
    game.difficulty = std::clamp(values[21], 0, 2);
    game.ownedWeapons = values[22] | 1;
    game.weaponSkin = std::clamp(values[23], 0, int(weapons.size()) - 1);
    game.sound = options & 1;
    game.unlockAwards();
    game.effects = options & 2;
    game.fps = options & 64 ? 120 : options & 4 ? 30 : 60;
    last = 0;
}
extern "C" JNIEXPORT jint JNICALL JNI(frame)(JNIEnv *, jclass, jlong now, jint w, jint h,
                                             jint input, jfloat x, jfloat y, jfloat drag) {
    auto &g = game;
    const int wallet = g.wallet, wave = g.waves.level;
    const int awardsBefore = g.newAwards;
    g.height = 360.f * h / w;
    g.cues = 0;
    if (input == 1)
        g.tap(x, y);
    if (input == 2) {
        if (g.screen == Screen::Settings)
            g.screen = g.previous;
        else if (g.screen == Screen::Awards)
            g.screen = Screen::Lifetime;
        else if (g.screen == Screen::Play || g.screen == Screen::Evolve)
            g.screen = Screen::Pause;
        else
            g.screen = Screen::Home;
    }
    if (input == 3 && g.screen == Screen::Play)
        g.screen = Screen::Pause;
    g.drag(drag);
    double dt = last && now > last ? (now - last) * 1.e-9 : 0;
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
    // Save on wave changes, purchases, pickups and newly earned cosmetics.
    bool checkpoint = wallet != g.wallet || wave != g.waves.level || (g.newAwards & ~awardsBefore);
    return (g.cues << 8) | (checkpoint ? 128 : 0) | (g.screen == Screen::Home ? 16 : 0) |
           (g.screen == Screen::Play ? 8 : 0) | g.frameFlags() | (g.effects ? 2 : 0) | int(g.sound);
}
