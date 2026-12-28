#include "game.h"
#include <cassert>
#include <chrono>
#include <cstdio>
using namespace mile;

static void stress() {
    Game g;
    g.start();
    for (int i = 0; i < 512; i++) {
        g.enemies.add(
            {float(24 + i % 20 * 16), float(80 + i / 20 * 21), 9, 0, 0, 999999, 999999, 0, i + 1});
    }
    for (int i = 0; i < 768; i++) {
        g.bullets.add({float(24 + i % 20 * 16), float(80 + i / 20 * 15), 0, -470, 10, 7, {}});
    }
    assert(g.enemies.count == 512 && g.bullets.count == 768);
    auto begin = std::chrono::steady_clock::now();
    for (int i = 0; i < 1000; i++) {
        auto frame = g;
        frame.collide();
        assert(frame.enemies[0].hp < 999999);
    }
    auto elapsed = std::chrono::steady_clock::now() - begin;
    printf("Full pools + copy, desktop: %.3f ms/pass\n",
           std::chrono::duration<double>(elapsed).count());
}
static void hordeChecks() {
    Game g;
    g.start();
    // Two bombers bridge a gap wider than one blast. A fourth target is out of range.
    for (int i = 0; i < 4; i++)
        g.enemies.add({50.f + i * 60, 200, 10, 0, 0, 10, 10, i < 2 ? Bomber : Walker, i + 1});
    g.bullets.add({50, 203, 0, -300, 10, 1, {}});
    g.collide();
    assert(g.streak == 3 && g.rings.count == 2 && g.score == 60 && g.enemies[3].hp == 10);
    for (int i = 0; i < 22; i++) {
        Zombie victim{};
        g.kill(victim);
    }
    assert(g.multiplier() == 5);
    g.streakTime = step;
    g.waves.spawn = 5;
    g.update();
    assert(g.multiplier() == 1 && g.streak == 0);
    for (bool spread : {true, false}) {
        g.start();
        g.crate = {180, 200, 10, 0, 0, 3, spread};
        for (int i = 0; i < 3; i++)
            g.bullets.add({180, 204, 0, -300, 10, 1, {}});
        g.collide();
        assert(!g.crate.hits && g.crate.boost > 0 && g.streak == 0);
        assert(g.shotCount() == (spread ? 3 : 1) && g.damage() == (spread ? 10 : 20));
        for (int i = 0; i < 361; i++)
            g.supply();
        assert(g.shotCount() == 1 && g.damage() == 10);
    }
    for (int i = 0; i < 12; i++) {
        assert(g.gun.tier() == std::min(4, 1 + i / 3));
        g.gun.apply(0);
    }
    g.start();
    assert(g.gun.tier() == 1 && !g.crate.hits && !g.rings.count);
    for (int i = 0; i < 1000; ++i) {
        g.waves.level = 1 + i % 20;
        g.waves.spawn = 0;
        g.enemies.count = 0;
        g.advanceWave();
        auto &w = g.waves;
        assert(w.packs == i + 1 && w.pack.count >= 9);
        if (!i)
            assert(w.pack.count == 15);
        int bombers = 0;
        for (auto &p : w.pack) {
            assert(p.x >= 35 && p.x <= 325);
            bombers += p.kind == Bomber;
        }
        assert(bombers == (w.shape == Rush ? 1 : 2));
        for (int tick = 0; tick < 600 && w.cursor < w.pack.count; ++tick)
            g.advanceWave();
        assert(g.enemies.count == w.pack.count && w.spawn > 0);
        for (auto &z : g.enemies)
            assert(z.y >= 47.99f && z.y <= 52 && z.speed == w.speed);
    }
}
static void multishotChecks() {
    Game g;
    g.start();
    for (int shots = 1; shots <= 3; ++shots) {
        assert(g.gun.pellets == shots);
        assert(g.gun.available(2) == (shots < 3));
        g.crate.spread = true;
        g.crate.boost = 3;
        g.update();
        assert(g.shotCount() == shots + 2 && g.damage() == g.gun.damage);
        g.bullets.count = 0;
        g.cool = 0;
        g.fire();
        assert(g.bullets.count == g.shotCount());
        for (auto &b : g.bullets)
            assert(b.vx >= b.vy * .10001f && b.vx <= -b.vy * .10001f);
        g.gun.apply(2);
    }
    assert(g.gun.pellets == 3 && g.gun.upgrades == 2);
    g.crate.boost = step;
    g.supply();
    assert(g.shotCount() == 3);
    g.crate = {};
    g.crate.delay = 0;
    g.supply();
    assert(g.crate.hits == 3 && g.crate.spread);
    for (int i = 0; i < 3; ++i)
        g.bullets.add({g.crate.x, g.crate.y + 4, 0, -300, 10, 1, {}});
    g.collide();
    assert(g.shotCount() == 5 && g.crate.boost == 6);
    for (int i = 0; i < 361; ++i)
        g.supply();
    assert(g.shotCount() == 3 && !g.gun.available(2));
    g.crate.delay = 0;
    g.supply();
    assert(g.crate.hits == 3 && !g.crate.spread);
}
static void modeChecks() {
    Game g;
    g.best = 234;
    g.bestWave = 4;
    g.tap(180, g.center() + 124);
    assert(g.laneMode && g.best == 0 && g.bestWave == 1);
    assert(g.lane.cost == 15 && g.lane.remaining == 15);
    g.waves.level = 3;
    auto hit = [&]() {
        g.bullets.add({299, g.laneY() + 25, 0, -470, 999, 7, {}});
        g.collide();
        assert(!g.bullets.count);
    };
    for (int i = 0; i < 14; i++)
        hit();
    assert(g.gun.pellets == 1 && g.lane.remaining == 1);
    hit();
    assert(g.gun.pellets == 2 && g.lane.remaining == 40 && g.lane.items[0] == 0);
    for (int i = 0; i < 60; i++) {
        int count = g.lane.remaining;
        for (int j = 0; j < count; j++)
            hit();
    }
    assert(g.gun.pellets == 3 && g.gun.pierce == 6);
    g.start();
    for (int i = 0; i < 400; i++)
        g.update();
    assert(g.gateY < 0 && !g.crate.hits && g.lane.remaining == 15);
    bool entered = false;
    for (auto &z : g.enemies)
        entered |= z.entryX != 0;
    assert(entered);
    g.screen = Screen::Home;
    g.tap(180, g.center() + 65);
    assert(!g.laneMode && g.best == 234 && g.bestWave == 4);
}
int main() {
    Game settings;
    settings.screen = Screen::Settings;
    assert(settings.fps == 60 && settings.frameFlags() == 0);
    settings.tap(180, settings.center() + 53);
    assert(settings.fps == 120 && settings.frameFlags() == 64);
    settings.tap(180, settings.center() + 53);
    assert(settings.fps == 30 && settings.frameFlags() == 4);
    settings.tap(180, settings.center() + 53);
    assert(settings.fps == 60 && settings.frameFlags() == 0);
    modeChecks();
    multishotChecks();
    hordeChecks();
    Game g;
    g.start();
    assert(g.bestWave == 1);
    g.waves.elapsed = 20;
    g.update();
    assert(g.bestWave == 2);
    g.start();
    assert(g.bestWave == 2 && g.waves.level == 1);
    // A close off-center zombie must never steer the volley.
    g.enemies.add({205, g.line() - 70, 10, 0, 0, 30, 30, 0, 1});
    g.fire();
    assert(g.bullets.count == 1 && g.bullets[0].vx == 0 && g.bullets[0].vy == -g.gun.speed);
    g.cool = 0;
    g.gun.pellets = 2;
    g.fire();
    assert(g.bullets[1].vx < 0 && g.bullets[1].vx == -g.bullets[2].vx);
    g.start();
    g.enemies.add({180, 200, 10, 0, 0, 30, 30, 0, 1});
    g.bullets.add({180, 205, 0, -300, 10, 2, {}});
    for (int i = 0; i < 4; i++)
        g.collide();
    assert(g.enemies[0].hp == 20);
    g.start();
    g.tap(330, 40);
    g.update();
    assert(g.time == 0 && g.screen == Screen::Pause);
    g.tap(180, g.center() + 65);
    g.drag(-500);
    for (int i = 0; i < 340; i++)
        g.update();
    assert(g.x < 36 && g.gun.pellets == 2);
    g.start();
    for (int i = 0; i < 340; i++)
        g.update();
    assert(g.gun.damage == 13);
    for (int k = 0; k < 4; k++) {
        g.start();
        g.seed = 313 + k;
        for (int i = 0; i < 60 * 300 && g.hp; i++) {
            if (g.gateY > 0)
                g.target = g.left == 2 || g.left == 4 ? 125 : 230;
            g.update();
            if (i == 340)
                assert(g.selected >= 0);
        }
        printf("time %.1f wave %d score %d health %d\n", g.time, g.waves.level, g.score, g.hp);
        assert(g.score > 0 && g.waves.level >= 2 && g.screen == Screen::Lost);
        int record = g.best;
        int waveRecord = g.bestWave;
        assert(waveRecord >= g.waves.level);
        g.tap(180, g.center() + 65);
        assert(g.score == 0 && g.hp == 100 && g.best == record && g.bestWave == waveRecord);
    }
    stress();
}
