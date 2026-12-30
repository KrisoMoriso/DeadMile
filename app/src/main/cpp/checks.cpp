#include "game.h"
#include <cassert>
#include <chrono>
#include <cmath>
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
    for (int i = 0; i < 45; i++) {
        assert(g.gun.tier() == 1 + (i >= 3) + (i >= 10) + (i >= 40));
        g.gun.apply(0);
    }
    g.start();
    assert(g.gun.tier() == 1 && !g.crate.hits && !g.rings.count);
    for (int i = 0; i < 1000; ++i) {
        g.waves.elapsed = 0;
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
            assert(z.y >= 47.99f && z.y <= 52 &&
                   z.speed == (z.type == Golden ? w.speed * 1.5f : w.speed));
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
    assert(g.crate.hits == 9 && g.crate.spread);
    for (int i = 0; i < 9; ++i)
        g.bullets.add({g.crate.x, g.crate.y + 4, 0, -300, 10, 1, {}});
    g.collide();
    assert(g.shotCount() == 5 && g.crate.boost == 6);
    for (int i = 0; i < 361; ++i)
        g.supply();
    assert(g.shotCount() == 3 && !g.gun.available(2));
    g.crate.delay = 0;
    g.supply();
    assert(g.crate.hits == 9 && !g.crate.spread);
}
static void modeChecks() {
    Game g;
    g.record().score = 234;
    g.record().wave = 4;
    g.tap(180, g.center() + 169);
    assert(g.laneMode && g.record().score == 0 && g.record().wave == 1);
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
    assert(g.gun.pellets == 2 && g.lane.remaining == 35 && g.lane.items[0] == 0);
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
    g.tap(180, g.center() + 112);
    assert(!g.laneMode && g.record().score == 234 && g.record().wave == 4);
}
static void progressionChecks() {
    Game g;
    int previousLife = 0;
    for (int d = 0; d < 3; ++d) {
        g.screen = Screen::Home;
        g.tap(96 + 84 * d, g.center() + 55);
        assert(g.difficulty == d);
        g.tap(180, g.center() + 112);
        assert(g.record().coins == 0 && !g.laneMode);
        g.waves.level = 5;
        g.spawnZombie(35, 100, Walker, 60);
        assert(g.enemies[0].hp > previousLife);
        previousLife = g.enemies[0].hp;
        int balance = g.wallet;
        for (int i = 0; i < 360; i++)
            g.dropCoins();
        assert(g.chests[0].hits == 9);
        for (int i = 0; i < 9; i++) {
            g.bullets.add({g.chests[0].x, g.chests[0].y + 5, 0, -470, 999, 7, {}});
            g.collide();
            if (i < 8)
                assert(g.wallet == balance);
        }
        int reward = 1 + 2 * d;
        assert(!g.chests[0].hits && g.wallet == balance + reward && g.record().coins == reward);
        assert(g.score == 0 && g.runCoins == reward);
        g.tap(330, 40);
        g.tap(180, g.center() + 65);
        assert(g.runCoins == reward);
        g.start();
        assert(!g.runCoins && g.record().coins == reward);
        g.screen = Screen::Home;
        g.tap(180, g.center() + 169);
        assert(g.laneMode && !g.record().coins);
        for (int i = 0; i < 1200; ++i) {
            g.scrollRoad();
            g.dropCoins();
        }
        assert(!g.chests[0].hits && !g.runCoins && g.wallet == balance + reward);
    }
    assert(g.wallet == 9);
    g.screen = Screen::Home;
    auto tap = [&](float x, float y) { g.tap(x, g.center() + y); };
    tap(115, 226);
    assert(g.screen == Screen::Shop);
    tap(shopX(1), shopY(1));
    tap(180, 177);
    assert(g.color == 0 && g.wallet == 9);
    tap(shopX(4), shopY(4));
    assert(g.wallet == 9 && g.color == 0);
    g.wallet = 90;
    tap(180, 177);
    assert(g.color == 4 && g.wallet == 0);
    tap(257, -113);
    assert(g.weaponTab && !g.unlocked(4));
    g.wallet = 90;
    tap(shopX(1), shopY(1));
    tap(180, 177);
    assert(g.weaponSkin == 1 && g.color == 4 && g.wallet == 0);
    for (int tab : {0, 1}) {
        tap(shopX(tab), -113);
        int equipped = g.equipped();
        for (int i : {0, equipped}) {
            tap(shopX(i), shopY(i));
            tap(180, 177);
            assert(g.equipped() == i && g.wallet == 0);
        }
    }
    tap(180, 234);
    assert(g.screen == Screen::Home && g.records[4].coins == 5);
    g.start();
    assert(g.weaponSkin == 1 && g.color == 4 && g.damage() == 10 && g.shotCount() == 1);
}
static void priceChecks() {
    Game g;
    for (bool weaponsTab : {false, true}) {
        g.weaponTab = weaponsTab;
        for (int i = 1; i < int(g.catalog().size()); ++i) {
            int price = g.catalog()[i].price;
            assert(price >= 30 * chestRewards[1] && price <= 300 * chestRewards[1]);
            g.preview = i;
            g.wallet = price - 1;
            g.equipPreview();
            assert(!g.unlocked(i) && g.wallet == price - 1);
            ++g.wallet;
            g.equipPreview();
            assert(g.equipped() == i && g.unlocked(i) && !g.wallet);
        }
    }
}
static void groundChecks() {
    for (Prop type : {Barrel, Car, Transformer, Barricade, Ammo}) {
        Game g;
        g.height = 800;
        g.start();
        g.prop = {type, 80, 90, 0, 1};
        g.puddles.add({180, 90});
        g.crate.y = g.chests[0].y = 90;
        g.crate.hits = 3;
        g.chests[0].hits = 6;
        for (int tick = 1; tick <= 900; ++tick) {
            g.scrollRoad();
            g.moveEnemies();
            if (tick <= 840) {
                assert(g.prop.hits && g.puddles.count == 1);
                assert(g.prop.y == g.puddles[0].y);
                assert(g.crate.y == g.prop.y && g.chests[0].y == g.prop.y);
                float expected = tick * roadSpeed * step;
                assert(std::abs(g.prop.y - 90 - expected) < .02f);
                assert(std::abs(g.roadOffset - std::fmod(expected, roadPeriod)) < .02f);
            }
            if (tick == 600)
                assert(g.hp == 100);
            if (tick == 690)
                assert(g.hp < 100);
        }
        assert(!g.prop.hits && !g.puddles.count && !g.crate.hits && !g.chests[0].hits);
    }
}
static void barricadeChecks() {
    Game g;
    g.start();
    g.prop = {Barricade, 180, 200, 0, 1};
    for (int i = 0; i < 12; ++i)
        g.bullets.add({180, 208, 0, -300, 10, 7, {}});
    g.collide();
    assert(g.prop.hits && !g.prop.flash && g.bullets.count == 12);
    for (auto &b : g.bullets)
        assert(b.hits == 7);
    g.bullets.count = 0;
    g.spawnZombie(180, 184, Walker, 90);
    g.bullets.add({180, 214, 0, -300, 10, 1, {}});
    for (int i = 0; i < 6; ++i)
        g.collide();
    assert(g.enemies[0].hp == 7 && !g.bullets.count);
    while (g.prop.hits) {
        g.scrollRoad();
        g.moveEnemies();
        assert(g.hp == 100 && g.enemies.count == 1);
        if (g.prop.hits)
            assert(g.enemies[0].y <= g.prop.y - 15.99f);
    }
}
static void objectChecks() {
    for (Prop type : {Barrel, Car, Transformer, Ammo}) {
        Game g;
        g.start();
        g.prop = {type, 100, 200, 0, type == Car ? 5 : 1};
        g.spawnZombie(150, 200, Bomber, 60);
        g.spawnZombie(212, 200, Walker, 60);
        while (g.prop.hits) {
            g.bullets.add({100, 204, 0, -300, 10, 1, {}});
            g.collide();
            if (g.prop.hits)
                assert(!g.streak);
        }
        assert(g.streak == ((type == Barrel || type == Car) ? 2 : 0));
        assert((g.enemies[0].stun > 0) == (type == Transformer));
        assert(g.bullets.count == (type == Ammo ? 24 : 0));
    }
}
static void eventChecks() {
    for (bool lane : {false, true})
        for (int event = Stampede; event <= GoldRush; event++) {
            Game g;
            g.laneMode = lane;
            g.start();
            g.waves.level = 4;
            g.waves.elapsed = 17;
            g.advanceWave();
            assert(g.waves.upcoming != Ordinary);
            g.enemies.count = 0;
            g.waves.upcoming = Event(event);
            g.waves.elapsed = 20;
            int boxes = 0;
            for (int t = 0; t < 1200; t++) {
                g.advanceWave();
                g.flank();
                g.scrollRoad();
                g.dropCoins();
                for (auto &c : g.chests)
                    if (c.hits && c.y == 55)
                        ++boxes;
                if (event == GoldRush && t == 500)
                    assert(g.chests[0].hits && g.chests[1].hits);
                if (event == SideRush)
                    assert(!g.waves.pack.count);
                if (t % 120 == 119) {
                    assert(g.enemies.count);
                    for (auto &z : g.enemies) {
                        if (event == Blitz)
                            assert(z.type == Runner);
                        if (event == Armored)
                            assert(z.type == Heavy);
                        if (event == Infestation)
                            assert(z.type == Small);
                        if (event == Stampede)
                            assert(z.type == Frail);
                    }
                }
            }
            assert(boxes == (event == GoldRush ? 3 : 1));
            g.waves.elapsed = 20;
            g.advanceWave();
            assert(!g.waves.event && g.waves.level == 6);
        }
}
static void roleChecks() {
    Game g;
    g.start();
    g.spawnZombie(160, 220, Shield, 60);
    g.spawnZombie(173, 180, Walker, 60);
    g.bullets.add({173, 184, 0, -300, 10, 7, {}});
    g.collide();
    assert(!g.bullets.count);
    assert(g.enemies[0].hp == 44 && g.enemies[1].hp == 17);
    g.spawnZombie(190, 200, Medic, 60);
    g.collide();
    assert(g.enemies[0].hp == 50);
    // Clip the outside of the plate beyond the body. A killing hit cannot pierce.
    g.bullets.add({177, 236, 0, -300, 50, 7, {}});
    g.collide();
    assert(!g.bullets.count && g.enemies[0].hp == 0 && g.enemies[1].hp == 17);
    g.bullets.add({173, 184, 0, -300, 10, 7, {}});
    g.collide();
    assert(g.bullets.count == 1 && g.bullets[0].hits == 6 && g.enemies[1].hp == 7);
    g.start();
    for (Kind type : {Splitter, Golden, Volatile}) {
        g.spawnZombie(120, 200, type, 60);
        g.bullets.add({120, 204, 0, -300, 100, 1, {}});
        g.collide();
    }
    g.moveEnemies();
    assert(g.enemies.count == 2 && g.enemies[0].type == Small && g.enemies[1].type == Small);
    assert(g.wallet == 1 && g.record().coins == 1 && g.puddles.count == 1);
    g.puddles[0] = {180, g.line(), 0};
    g.moveEnemies();
    assert(g.hp == 90);
    for (bool dodge : {true, false}) {
        g.start();
        assert(!g.puddles.count && !g.prop.hits && !g.waves.event);
        g.spawnZombie(60, g.line() - 190, Leaper, 65);
        g.moveEnemies();
        assert(g.enemies[0].aim == 180);
        if (dodge)
            g.x = 300;
        for (int i = 0; i < 65; i++)
            g.moveEnemies();
        assert(g.hp == (dodge ? 100 : 85));
    }
}
static void enduranceChecks() {
    for (int difficulty = 0; difficulty < 3; ++difficulty)
        for (bool lane : {false, true}) {
            Game g;
            g.laneMode = lane;
            g.difficulty = difficulty;
            g.seed = 1729 + difficulty;
            g.effects = !lane;
            g.start();
            Event last = Ordinary;
            int peak = 0;
            while (g.waves.level < 42) {
                // Exercise late waves and checkpoint accounting independently of player skill.
                g.immune = 1;
                if (g.waves.elapsed < step) {
                    assert(bool(g.waves.event) == eventWave(g.waves.level));
                    assert(g.boss.active() == Boss::due(g.waves.level));
                    if (g.waves.event) {
                        assert(last != g.waves.event);
                        last = g.waves.event;
                    }
                }
                if (g.boss.active()) {
                    for (auto &z : g.enemies)
                        if (z.type >= BossLeft) {
                            g.target = z.x;
                            break;
                        }
                } else if (g.hasChest()) {
                    for (auto &c : g.chests)
                        if (c.hits && c.y < g.line())
                            g.target = c.x;
                } else if (g.prop.hits)
                    g.target = g.prop.x;
                else
                    g.target = lane ? 299 : 180;
                assert(g.time < 1200);
                g.update();
                if (g.reward[0] >= 0)
                    g.tap(180, g.center() + cardY(0));
                if (g.screen == Screen::Evolve)
                    g.tap(180, g.center() + cardY(difficulty % 2));
                peak = std::max(peak, g.enemies.count);
                assert(g.screen == Screen::Play && g.enemies.count < 512);
                assert(g.runCoins == g.wallet && g.wallet == g.record().coins);
            }
            assert(g.total.bossMask == 63 && g.earned(awards[6]));
            printf("Mode %d difficulty %d peak enemies %d coins %d\n", lane, difficulty, peak,
                   g.wallet);
        }
}
static void evolutionChecks() {
    Game g;
    for (bool lane : {false, true}) {
        g.laneMode = lane;
        g.start();
        g.grant(7);
        assert(!g.gun.upgrades);
        unsigned seen = 0;
        for (int n = 1; n <= 45; ++n) {
            if (lane) {
                g.lane.remaining = 1;
                g.hitLane();
            } else {
                g.gateDelay = 0;
                g.gateY = g.line();
                g.left = g.right = 0;
            }
            g.update();
            assert(g.gun.upgrades == n);
            if (n != 10 && n != 40) {
                assert(g.screen == Screen::Play);
                continue;
            }
            assert(g.screen == Screen::Evolve);
            for (int i = 0; i < 2; ++i) {
                unsigned flag = 1u << g.mods.offer(i);
                assert(!(seen & flag));
                seen |= flag;
            }
            auto chosen = g.mods.offer(lane);
            float t = g.time;
            g.tap(180, g.center() - 180);
            g.update();
            assert(g.screen == Screen::Evolve && g.time == t);
            g.screen = Screen::Pause;
            g.tap(180, g.center() + 65);
            assert(g.screen == Screen::Evolve && g.mods.offer(lane) == chosen);
            g.tap(180, g.center() + cardY(lane));
            assert(g.screen == Screen::Play && g.mods.has(chosen));
        }
        assert(g.mods.taken == 2 && g.mods.has(g.mods.deck[0]) && g.mods.has(g.mods.deck[1]));
    }
    g.laneMode = false;
    g.start();
    assert(!g.mods.active && !g.mods.taken && !g.traces.count);
    auto enemy = [&](float x, float y, Kind type = Walker) {
        g.enemies.add({x, y, 10, 60, 0, 100, 100, type, ++g.serial});
    };
    auto shoot = [&](int volley = 1) {
        g.cool = 0;
        g.mods.volleys = volley - 1;
        g.fire();
        g.collide();
    };
    float y = g.line() - 20;
    g.mods.active = (1 << Fire) | (1 << Cryo);
    g.gun.damage = 20;
    enemy(180, y - 100);
    g.bullets.add({180, y - 98, 0, -300, 20, 1, {}});
    g.collide();
    auto &z = g.enemies[0];
    assert(z.burn == 60 && z.chill == 90);
    g.moveEnemies();
    assert(std::abs(z.y - (y - 100 + .55f)) < .001f);
    for (int i = 0; i < 60; ++i)
        g.collide();
    assert(z.hp == 60 && !z.burn);
    g.start();
    g.mods.active = 1 << Electric;
    g.seed = 4;
    for (int i = 0; i < 4; ++i)
        enemy(180 + 40 * i, y);
    shoot();
    assert(g.traces.count == 2 && g.enemies[1].hp == 95 && g.enemies[2].hp == 95 &&
           g.enemies[3].hp == 100);
    g.start();
    g.mods.active = 1 << Explosive;
    enemy(180, y);
    enemy(220, y);
    shoot(9);
    assert(g.enemies[1].hp == 100);
    shoot(10);
    assert(g.rings.count == 1 && g.enemies[1].hp == 90);
    g.start();
    g.mods.active = 1 << Ricochet;
    g.x = 35;
    enemy(35, y);
    shoot();
    assert(g.bullets.count == 1 && g.bullets[0].vx < 0);
    for (int i = 0; i < 3; ++i)
        g.collide();
    assert(g.bullets.count == 1 && g.bullets[0].vx > 0 && g.enemies[0].hp == 90);
    enemy(g.bullets[0].x, g.bullets[0].y);
    g.collide();
    assert(!g.bullets.count && g.enemies[1].hp == 95);
    g.start();
    g.mods.active = 1 << Railgun;
    enemy(180, 400);
    enemy(180, 300, Shield);
    enemy(180, 200);
    g.enemies[1].hp = 10;
    shoot(18);
    assert(g.traces.count == 1 && g.enemies[0].hp == 70 && g.enemies[1].hp <= 0 &&
           g.enemies[2].hp == 100);
    g.start();
    g.mods.active = 1 << Critical;
    g.seed = 8;
    enemy(180, y);
    shoot();
    assert(g.enemies[0].hp == 70 && g.numbers[0].critical);
    g.laneMode = true;
    g.start();
    g.effects = false;
    g.mods.active = (1 << Railgun) | (1 << Explosive);
    g.x = 299;
    g.chests[0] = {299, 450, 0, 0, 6, 3};
    shoot(90);
    for (int i = 0; i < 60; i++)
        g.collide();
    assert(!g.traces.count && g.chests[0].hits == 5 && g.lane.remaining == 15);
    shoot(180);
    g.chests = {};
    for (int i = 0; i < 60; i++)
        g.collide();
    assert(g.lane.remaining == 14 && !g.rings.count);
}
static void bossChecks() {
    for (bool lane : {false, true})
        for (int wave : {10, 15, 20, 40}) {
            Game g;
            g.laneMode = lane;
            g.difficulty = 1;
            g.start();
            g.waves.level = wave - 1;
            g.waves.elapsed = 17;
            g.advanceWave();
            assert(!g.waves.upcoming);
            g.enemies.count = 0;
            g.waves.elapsed = 20;
            g.advanceWave();
            assert(g.boss.active() && !g.waves.event && !g.waves.pack.count);
            assert(g.record().wave == wave && g.waves.level == wave);
            assert(g.boss.kind == (wave == 15   ? BossKind::Mother
                                   : wave == 20 ? BossKind::Convoy
                                                : BossKind::Juggernaut));
            int opening = g.boss.tick;
            g.tap(330, 40);
            g.update();
            assert(g.boss.tick == opening && g.screen == Screen::Pause);
            g.tap(180, g.center() + 65);
            int cost = g.lane.remaining;
            g.gateY = g.line();
            g.gateDelay = 0;
            g.immune = 30;
            // Keep every section intact until the scripted destruction below.
            for (auto &z : g.enemies)
                z.hp = z.maxHp = 1000000;
            g.x = g.target = 325;
            for (int i = 0; i < 1300; ++i)
                g.update();
            assert(g.waves.level == wave && g.boss.active());
            assert(!g.gun.upgrades && g.lane.remaining == cost && !g.hasChest());
            auto destroy = [&](int type) {
                for (auto &z : g.enemies)
                    if (z.type == type) {
                        z.hp = 0;
                        g.moveEnemies();
                        return;
                    }
                assert(false);
            };
            if (g.boss.kind != BossKind::Mother) {
                int before = g.enemies.count;
                destroy(BossLeft);
                if (wave == 20)
                    assert(g.enemies.count == before + 7);
                assert(g.boss.active() && !g.wallet);
                destroy(BossRight);
                assert(g.boss.active() && !g.wallet);
            }
            destroy(BossCore);
            assert(!g.boss.active() && g.victory > 0 && g.waves.level == wave + 1);
            assert(g.wallet == 9 && g.runCoins == 9 && g.record().coins == 9 && g.armor == 1);
            assert(g.screen == Screen::Evolve && g.reward[0] != g.reward[1]);
            for (int id : g.reward)
                assert(id == 0 || id == 1 || id == 3 || id == 4);
            auto offered = g.reward;
            g.screen = Screen::Pause;
            g.tap(180, g.center() + 65);
            assert(g.screen == Screen::Evolve && offered == g.reward);
            g.tap(180, g.center() + cardY(lane));
            assert(g.gun.upgrades == 1 && g.screen == Screen::Play && g.reward[0] < 0);
            assert(g.lane.remaining == cost);
            g.immune = 0;
            g.hurt(20);
            assert(!g.armor && g.hp == 100);
            g.update();
            assert(g.wallet == 9 && g.record().wave == wave + 1);
            g.start();
            assert(!g.boss.active() && !g.armor && !g.victory && g.wallet == 9);
        }
    for (int wave : {10, 15, 20})
        for (bool dodge : {false, true}) {
            Game g;
            g.start();
            g.waves.level = wave;
            g.beginBoss();
            while (g.boss.tick < Boss::lockOn)
                g.updateBoss();
            assert(g.boss.warning() && g.hp == 100 && g.boss.aim == 180);
            if (wave == 15)
                assert(g.enemies.count == 6);
            if (dodge)
                g.x = 310;
            for (int i = Boss::lockOn; i < Boss::impact; ++i)
                g.updateBoss();
            assert(g.hp == (dodge ? 100 : wave == 10 ? 70 : 80));
        }
}
static void statsChecks() {
    Game g;
    g.start();
    for (int wave = 1; wave <= 61; wave++) {
        g.waves.level = wave;
        assert(g.district() == ((wave - 1) % 30) / 5);
    }
    g.start();
    g.gun.pellets = 3;
    g.gun.pierce = 2;
    g.spawnZombie(180, 200, Walker, 60);
    g.fire();
    assert(g.run.shots == 3 && !g.run.hits);
    g.bullets.count = 1;
    g.bullets[0] = {180, 204, 0, -300, 50, 3, {}};
    g.spawnZombie(180, 200, Walker, 60);
    g.collide();
    assert(g.run.hits == 1 && g.run.damage == 34 && g.total.kills == 2 && g.run.streak == 2);
    assert(g.run.accuracy() > 33 && g.run.accuracy() < 34);
    g.bank(5);
    g.start();
    assert(g.run.shots == 0 && !g.run.damage && g.total.shots == 3 && g.total.coins == 5);
    // Two simultaneous detonations must count as two separate chains.
    for (int x : {60, 260}) {
        for (int i = 0; i < 8; i++)
            g.spawnZombie(x, 200 + i * 15, Bomber, 70);
        g.bullets.add({float(x), 203, 0, -300, 50, 1, {}});
    }
    g.collide();
    assert(g.total.chain == 8 && g.run.kills == 16);
    g.start();
    for (int i = 0; i < 15; i++)
        g.spawnZombie(150, 200 + i * 20, Bomber, 70);
    g.bullets.add({150, 203, 0, -300, 50, 1, {}});
    g.collide();
    g.unlockAwards();
    assert(g.earned(awards[4]) && g.run.chain == 15);
    g.start();
    g.hurt(10);
    g.grant(7);
    g.waves.level = 9;
    g.waves.elapsed = 20;
    g.update();
    assert(g.hp == 100 && !g.earned(awards[2]));
    g.start();
    g.waves.level = 9;
    g.waves.elapsed = 20;
    g.update();
    assert(g.earned(awards[2]));
    g.start();
    g.records[5].wave = 20;
    g.records[0].score = 2000000;
    g.unlockAwards();
    assert(g.earned(awards[1]) && g.earned(awards[5]));
    g.screen = Screen::Home;
    auto tap = [&](float x, float y) { g.tap(x, g.center() + y); };
    tap(180, 226);
    assert(g.screen == Screen::Lifetime);
    tap(180, 178);
    assert(g.screen == Screen::Awards);
    tap(180, awardY(0));
    assert(!g.color);
    g.total.kills = 10000;
    g.total.streak = 250;
    g.total.bossMask = 63;
    g.unlockAwards();
    for (int i = 0; i < 7; i++) {
        auto &a = awards[i];
        assert(g.earned(a));
        tap(180, awardY(i));
        assert((a.weapon ? g.weaponSkin : g.color) == a.index);
    }
    assert(g.wallet == 5 && g.color == 11 && g.weaponSkin == 10);
    tap(180, 235);
    tap(180, 235);
    tap(110, 226);
    assert(g.screen == Screen::Shop && g.preview < int(g.catalog().size()));
    tap(257, -113);
    assert(g.preview < int(g.catalog().size()));
    g.start();
    assert(g.earned(awards[0]) && !g.newAwards && g.damage() == 10 && g.shotCount() == 1);
    g.screen = Screen::Lost;
    tap(110, 222);
    assert(g.screen == Screen::Settings);
    tap(180, 136);
    assert(g.screen == Screen::Lost);
    tap(250, 222);
    assert(g.screen == Screen::Home);
}
static void expansionChecks() {
    Game g;
    for (int wave = 1; wave <= 70; ++wave) {
        assert(Boss::due(wave) == (wave >= 10 && wave % 5 == 0));
        assert(eventWave(wave) == (wave == 5 || (wave >= 12 && (wave - 12) % 5 == 0)));
        assert(!eventWave(wave) || !Boss::due(wave));
        if (Boss::due(wave))
            assert(int(Boss::at(wave)) == ((wave - 10) % 30) / 5);
    }
    g.total.bossMask = 7;
    g.unlockAwards();
    assert(!g.earned(awards[6]));
    g.owned |= 1 << 11;
    g.unlockAwards();
    assert(g.earned(awards[6]));
    auto begin = [&](int wave) {
        g.start();
        g.waves.level = wave;
        g.beginBoss();
    };
    auto advance = [&](int n) {
        for (int i = 0; i < n; ++i)
            g.updateBoss();
    };
    auto remove = [&](int type) {
        for (auto &z : g.enemies)
            if (z.type == type) {
                z.hp = 0;
                g.moveEnemies();
                return;
            }
        assert(false);
    };
    auto &b = g.boss;
    begin(25);
    int fast = b.recoverySkip();
    advance(Boss::lockOn - b.tick);
    g.bullets.add({180, 190, 0, -300, 10, 1, {}});
    g.collide();
    assert(g.run.damage == 20 && g.numbers[0].value == 20);
    advance(Boss::windup);
    assert(g.puddles.count == 3);
    float y = g.puddles[0].y;
    g.scrollRoad();
    assert(std::abs(g.puddles[0].y - y - roadSpeed * step) < .001f);
    remove(BossLeft);
    assert(b.recoverySkip() < fast);
    remove(BossCore);
    assert(!b.active() && !g.enemies.count && g.waves.level == 26);
    begin(30);
    advance(Boss::cycle - b.tick);
    assert(b.attacker == BossRight);
    remove(BossLeft);
    advance(89);
    assert(!b.enraged());
    advance(1);
    assert(b.enraged());
    remove(BossRight);
    assert(g.waves.level == 31 && g.armor == 1);
    begin(30);
    remove(BossRight);
    remove(BossLeft);
    assert(!b.active() && g.armor == 1);
    begin(35);
    advance(Boss::lockOn - b.tick);
    assert(b.slams == 1);
    remove(BossLeft);
    assert(b.slams == 1);
    advance(Boss::strike + 12 - b.tick);
    assert(b.followUp);
    advance(Boss::lockOn - b.tick);
    assert(b.slams == 2 && b.width == 26);
    remove(BossRight);
    b.tick = Boss::lockOn - 1;
    advance(1);
    assert(b.width == 36);
    remove(BossCore);
    assert(b.heart && b.active() && !g.armor);
    advance(Boss::lockOn - b.tick);
    assert(b.slams == 3 && b.warning());
    g.immune = 0;
    g.x = b.strikeX(2);
    int hp = g.hp;
    advance(Boss::windup);
    assert(g.hp == hp - 20);
    remove(BossCore);
    assert(g.waves.level == 36 && g.armor == 1);
    begin(40);
    assert(b.haste == 36);
    begin(340);
    assert(b.haste == 66);
}
static void attackChecks() {
    Game g;
    g.effects = false;
    g.difficulty = 1;
    auto &b = g.boss;
    auto begin = [&](int wave) {
        g.start();
        g.waves.level = wave;
        g.beginBoss();
    };
    auto advanceTo = [&](int tick) {
        assert(b.tick <= tick);
        for (int n = tick - b.tick; n > 0; --n)
            g.updateBoss();
        assert(b.tick == tick);
    };
    bool sawPair = false, sawSingle = false, sawDouble = false;
    for (int wave : {10, 15, 20, 25, 30, 35}) {
        int first = -1, recovery = -1;
        bool variedStart = false, variedRecovery = false;
        for (int seed = 1; seed <= 32; ++seed) {
            g.seed = seed * 7919;
            begin(wave);
            if (first < 0)
                first = b.tick;
            variedStart |= b.tick != first;
            advanceTo(Boss::lockOn);
            if (wave == 15)
                assert(b.callingFlanks());
            if (wave == 20) {
                assert(g.enemies.count == 9);
                for (int i = 3; i < 9; ++i)
                    assert(g.enemies[i].type == Runner);
            }
            if (wave == 30) {
                sawPair |= b.paired();
                sawSingle |= !b.paired();
            }
            float locked = b.strikeX(0);
            g.x = 310;
            for (int tick = 0; tick < Boss::windup; ++tick) {
                assert(b.warning() && b.strikeX(0) == locked && g.hp == 100);
                g.updateBoss();
            }
            assert(!b.warning() && b.tick == Boss::strike);
            if (wave == 15) {
                int left = 0, right = 0;
                for (auto &z : g.enemies) {
                    if (z.entryX != 0)
                        (z.x < 180 ? left : right)++;
                }
                assert(left && right && left + right == 5 && !b.callingFlanks());
            }
            if (wave == 30 && b.paired()) {
                assert(b.strikeX(1) - b.strikeX(0) == 176);
                g.x = b.strikeX(seed % 2);
                advanceTo(Boss::impact);
                assert(g.hp == 80 && b.partY(BossLeft) == g.line() &&
                       b.partY(BossRight) == g.line());
            }
            if (wave == 35) {
                advanceTo(Boss::strike + 11);
                g.updateBoss();
                assert(b.followUp && b.tick < Boss::lockOn);
                advanceTo(Boss::lockOn);
                assert(b.warning() && b.aim == 310);
                g.x = 35;
                advanceTo(Boss::strike);
                assert(g.hp == 100);
            }
            advanceTo(Boss::cycle - 1);
            g.updateBoss();
            assert(b.tick < Boss::lockOn);
            if (recovery < 0)
                recovery = b.tick;
            variedRecovery |= b.tick != recovery;
            if (b.followUp) {
                assert(wave == 10);
                sawDouble = true;
                advanceTo(Boss::lockOn);
                assert(b.warning() && b.aim > locked);
                advanceTo(Boss::cycle - 1);
                g.updateBoss();
                assert(!b.followUp);
            }
        }
        assert(variedStart && variedRecovery);
    }
    assert(sawPair && sawSingle && sawDouble);
}

static void earlyBalanceChecks() {
    Game g;
    for (int difficulty = 0; difficulty < 3; ++difficulty) {
        g.difficulty = difficulty;
        g.start();
        // Leave only the medkit available to check the eligibility boundary without luck.
        g.gun.damage = Weapon::maxDamage;
        g.gun.rate = Weapon::maxRate;
        g.gun.speed = Weapon::maxSpeed;
        g.gun.pellets = Weapon::maxPermanentShots;
        g.gun.pierce = Weapon::maxPierce;
        g.hp = 76;
        assert(g.rollUpgrade(g.gun, -1, false) == -1);
        g.hp = 75;
        assert(g.rollUpgrade(g.gun, -1, false) == 7);
        g.grant(7);
        assert(g.hp == 100 - 5 * difficulty && g.gun.upgrades == 0);
    }

    g.difficulty = 1;
    g.start();
    int previous = 0;
    for (int wave = 1; wave <= 16; ++wave) {
        auto &w = g.waves;
        w.level = wave;
        // Sample the pack planner directly, including depths normally occupied by bosses.
        for (int attempt = 0; attempt < 64; ++attempt) {
            g.enemies.count = 0;
            w.spawn = 0;
            w.elapsed = 0;
            w.cursor = w.pack.count;
            g.advanceWave();
            if (w.shape == SplitPack)
                break;
        }
        assert(w.shape == SplitPack);
        assert(w.pack.count >= previous && (!previous || w.pack.count - previous <= 6));
        if (wave == 8)
            assert(w.pack.count == 50);
        if (wave >= 15)
            assert(w.pack.count == 76);
        previous = w.pack.count;
    }
}

static void pressureChecks() {
    Game g;
    g.start();
    assert(g.gun.crateHits(true) == 9 && g.gun.crateHits(false) == 3);
    g.gun.rate = 10;
    g.gun.pellets = 2;
    g.chestDelay = g.crate.delay = 0;
    g.dropCoins();
    g.supply();
    auto &chest = g.chests[0];
    assert(chest.required == 30 && chest.hits == 30 && g.crate.required == 10);
    g.gun.rate = 20;
    g.gun.pellets = 3;
    assert(g.gun.crateHits(true) == 90);
    g.gun.rate = 32;
    assert(g.gun.crateHits(true) == 144 && g.gun.crateHits(false) == 48);
    g.dropCoins();
    g.supply();
    assert(chest.hits == 30 && g.crate.hits == 10);
    for (int i = 0; i < 30; ++i) {
        g.bullets.add({chest.x, chest.y + 4, 0, -300, 10, 7, {}});
        g.collide();
        assert(chest.hits == 29 - i && g.runCoins == (i == 29));
    }

    g.start();
    g.waves.level = 2;
    g.crate.x = 307;
    g.crate.y = 60;
    g.crate.hits = 3;
    g.chestDelay = 0;
    g.dropCoins();
    assert(g.chests[0].x == 56 && g.crate.x == 307);
    g.crate = {};
    g.crate.delay = 0;
    g.supply();
    assert(g.crate.x == 307 && g.chests[0].x == 56);

    for (int d = 0; d < 3; ++d) {
        g.difficulty = d;
        g.start();
        g.waves.level = 21;
        int largest = 0;
        for (int i = 0; i < 60; ++i) {
            g.waves.elapsed = g.waves.spawn = 0;
            g.waves.cursor = g.waves.pack.count;
            g.advanceWave();
            largest = std::max(largest, g.waves.pack.count);
            if (!i)
                continue;
            int roles = 0;
            for (auto &p : g.waves.pack)
                roles += p.kind >= Splitter;
            assert(roles >= 1 + d && roles <= 3);
        }
        constexpr int peak[] = {70, 76, 82};
        assert(largest == peak[d]);

        g.start();
        g.waves.level = 25;
        for (int i = 0; i < 200; ++i) {
            g.ambush = {};
            g.ambush.delay = 0;
            g.flank();
            if (g.ambush.both)
                break;
        }
        assert(g.ambush.warns(-1) && g.ambush.warns(1));
        for (int i = 0; i < 50; ++i)
            g.flank();
        assert(!g.enemies.count);
        g.flank();
        g.flank();
        assert(g.enemies.count == 2 && g.enemies[0].x + g.enemies[1].x == 360);

        g.start();
        g.waves.level = 15;
        g.armor = Game::maxArmor;
        g.beginBoss();
        assert(g.boss.unit == 225 + 45 * d);
        assert(g.boss.tick >= 0 && g.boss.tick < Boss::lockOn);
        g.enemies[0].hp = 0;
        g.moveEnemies();
        assert(g.armor == 3 && g.runCoins == 3 * chestRewards[d] && g.reward[0] >= 0);
    }
}

static void balanceChecks() {
    Game g;
    g.start();
    assert(g.damage() == 10 && g.scaledHealth(17) == 17);
    g.gun.apply(3);
    assert(g.gun.damage == 10.5f && g.gun.speed == 555);
    g.gun.apply(3);
    assert(g.damage() == 11);
    g.gun.apply(5);
    assert(g.damage() == 14 && g.gun.rate == 5.5f);
    g.gun.apply(6);
    assert(g.damage() == 13 && g.gun.rate == 6.5f);
    g.gun.apply(1);
    assert(g.gun.rate == 7);
    for (bool lane : {false, true}) {
        g.laneMode = lane;
        for (int w = 1; w <= 100; ++w) {
            g.waves.level = w;
            g.difficulty = 2;
            int hard = g.scaledHealth(17, true);
            assert(hard == g.scaledHealth(17));
            g.difficulty = 1;
            g.enemies.count = 0;
            g.spawnZombie(180, 100, Walker, 60);
            int life = g.enemies[0].hp;
            int original = g.scaledHealth(17);
            assert(life >= original && life <= hard);
            if (w == 1)
                assert(life == 17);
            if (w >= 5) {
                int target = original + (original + 2) / 4;
                assert(life == std::max(original, std::min(target, hard - 1)));
                if (w >= 31)
                    assert(life == target);
            }
        }
        for (int w : {10, 18, 31, 100, 180, 240, 400}) {
            g.waves.level = w;
            g.difficulty = 0;
            int easy = g.scaledHealth(17);
            g.difficulty = 1;
            int normal = g.scaledHealth(17);
            g.difficulty = 2;
            assert(easy < normal && normal < g.scaledHealth(17));
            int hp = g.scaledHealth(62);
            ++g.waves.level;
            assert(hp < g.scaledHealth(62) && hp < 10000000);
        }
        g.start();
        g.gun.upgrades = 9;
        g.offerReward();
        g.tap(180, g.center() + cardY(0));
        assert(g.gun.upgrades == 10 && g.screen == Screen::Evolve && g.reward[0] < 0);
        g.tap(180, g.center() + cardY(1));
        assert(g.mods.taken == 1 && g.screen == Screen::Play);
    }
    g.start();
    g.gun.upgrades = 3;
    g.selected = 0;
    g.gun.damage = Weapon::maxDamage;
    g.gun.pellets = Weapon::maxPermanentShots;
    g.gun.speed = Weapon::maxSpeed;
    g.gun.rate = Weapon::maxRate;
    g.gun.pierce = Weapon::maxPierce;
    for (int i = 0; i < 7; ++i)
        g.gun.apply(i);
    assert(g.gun.rate == 32 && g.gun.damage == 999999 && g.gun.upgrades == 3);
    g.crate.boost = 6;
    assert(g.damage() == 1999998);
    g.offerReward();
    g.refreshLane();
    assert(g.reward[0] < 0 && g.lane.items[0] < 0);
    g.gun.pierce--;
    g.refreshLane();
    assert(g.lane.items[0] == 4 && g.lane.items[1] < 0);
    g.offerReward();
    assert(g.reward[0] == 4 && g.reward[1] < 0);
    g.tap(180, g.center() + cardY(1));
    assert(g.screen == Screen::Evolve);
    g.tap(180, g.center() + cardY(0));
    assert(g.lane.items[0] < 0 && g.gun.pierce == 6);
    g.laneMode = false;
    g.gateDelay = step;
    g.gates();
    assert(g.gateY < 0);
    g.gun.rate -= .5f;
    g.gateDelay = step;
    g.gates();
    assert(g.left == 1 && g.right < 0);
    g.gateY = g.line();
    g.gates();
    assert(g.gun.rate == Weapon::maxRate);
    g.waves.level = 25;
    g.beginBoss();
    assert(g.boss.unit > 0 && g.enemies[2].hp == 3 * g.boss.unit);
}

int main() {
    attackChecks();
    earlyBalanceChecks();
    pressureChecks();
    balanceChecks();
    expansionChecks();
    statsChecks();
    bossChecks();
    evolutionChecks();
    enduranceChecks();
    roleChecks();
    eventChecks();
    groundChecks();
    barricadeChecks();
    objectChecks();
    priceChecks();
    progressionChecks();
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
    assert(g.record().wave == 1);
    g.waves.elapsed = 20;
    g.update();
    assert(g.record().wave == 2);
    g.start();
    assert(g.record().wave == 2 && g.waves.level == 1);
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
    assert(g.gun.damage == 11);
    for (int k = 0; k < 4; k++) {
        g.start();
        g.seed = 313 + k;
        for (int i = 0; i < 60 * 300 && g.hp; i++) {
            if (g.gateY > 0)
                g.target = g.left == 2 || g.left == 4 ? 125 : 230;
            g.update();
            if (g.screen == Screen::Evolve)
                g.tap(180, g.center() + cardY(k % 2));
            if (i == 340)
                assert(g.selected >= 0);
        }
        printf("time %.1f wave %d score %d health %d\n", g.time, g.waves.level, g.score, g.hp);
        assert(g.score > 0 && g.waves.level >= 2 && g.screen == Screen::Lost);
        int record = g.record().score;
        int waveRecord = g.record().wave;
        assert(waveRecord >= g.waves.level);
        g.tap(180, g.center() + 163);
        assert(g.score == 0 && g.hp == 100 && g.record().score == record &&
               g.record().wave == waveRecord);
    }
    stress();
}
