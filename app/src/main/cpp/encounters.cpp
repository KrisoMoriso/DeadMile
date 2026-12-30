#include "game.h"
#include <cmath>

namespace mile {
static void planPack(Game &game) {
    auto &w = game.waves;
    if (w.packs)
        w.shape = Formation((int(w.shape) + 1 + game.random(3)) % 4);
    w.speed = (w.shape == Rush ? 102.f : 62.f) + std::min(w.level * 4, 84) + 6 * game.difficulty;
    // Round the number of enemies after scaling each formation. Reach the original maximum at
    // wave 15.
    const int baseRows = w.shape == Cluster     ? 5
                         : w.shape == SplitPack ? 2
                         : w.shape == Rush      ? 4
                                                : 3;
    const float depth = 5.f * std::min(w.level - 1, 14) / 14;
    const float rows = baseRows + depth;
    auto packSize = [](float count) { return int(count + .5f); };
    w.cursor = w.pack.count = 0;
    float anchor = w.packs++ == 0 ? 102.f : 65.f + game.random(231);
    // Lane already funnels enemies into a narrower road and offers no medkits.
    const int density = game.difficulty + (game.laneMode ? 0 : 1);
    auto crowd = [&](int count, float center, float limit, int bombers, int heavies) {
        // Preserve the introductory pack and scripted event sizes. A split pack
        // peaks at 36 + 46 on Hard.
        if (!w.event && w.packs > 1)
            count += (count * density + 5) / 10;
        float radius = std::sqrt(float(count)) * (w.shape == Rush ? 12.f : 14.f);
        float rx = std::min(limit, radius * (.86f + game.random(39) * .01f));
        float ry = radius * radius / rx;
        center = std::clamp(center, 35.f + rx, 325.f - rx);
        int start = w.pack.count;
        for (int i = 0; i < count; ++i) {
            Kind kind = i < heavies             ? Heavy
                        : i < heavies + bombers ? Bomber
                        : w.shape == Rush       ? Runner
                                                : Walker;
            // Keep the best fallback so even a crowded pack has bounded placement cost.
            float best = -1;
            Arrival chosen{};
            for (int attempt = 0; attempt < 32; ++attempt) {
                float u = (game.random(2001) - 1000) * .001f;
                float v = (game.random(2001) - 1000) * .001f;
                if (u * u + v * v > 1 && attempt < 31)
                    continue;
                float x = center + rx * u, y = ry * v;
                float clearance = 1.e6f;
                for (int j = start; j < w.pack.count; ++j) {
                    auto &p = w.pack[j];
                    float dx = x - p.x, dy = y - p.behind;
                    float gap = (kind == Heavy || p.kind == Heavy) ? 23.f
                                : w.shape == Rush                  ? 15.f
                                                                   : 18.f;
                    clearance = std::min(clearance, (dx * dx + dy * dy) / (gap * gap));
                }
                if (clearance > best) {
                    best = clearance;
                    chosen = {x, y, kind};
                }
                if (best >= 1)
                    break;
            }
            w.pack.add(chosen);
        }
    };
    int heavy = w.level >= 2 ? 1 : 0;
    if (!w.event || w.event == GoldRush)
        switch (w.shape) {
        case Cluster:
            crowd(packSize(3 * rows), anchor, 100, 2, heavy);
            break;
        case SplitPack:
            crowd(packSize(4 * rows), 98, 60, 1, heavy);
            crowd(packSize(5 * rows), 262, 60, 1, 2 * heavy);
            break;
        case Rush:
            crowd(packSize(3 * rows), anchor, 90, 1, 0);
            break;
        case Swarm:
            crowd(packSize(rows < 5 ? rows * rows : 9 * rows - 20), anchor, 140, 2, heavy);
            break;
        }
    auto eventPack = [&](float count, Kind kind, float pace) {
        w.pack.count = 0;
        crowd(packSize(count), anchor, 135, 0, 0);
        for (auto &p : w.pack)
            p.kind = kind;
        w.speed = pace + std::min(w.level * 4, 84) + 6 * game.difficulty;
    };
    switch (w.event) {
    case Stampede:
        eventPack(32 + 4 * depth, Frail, 75);
        break;
    case Blitz:
        eventPack(14 + 2 * depth, Runner, 110);
        break;
    case Demolition:
        eventPack(24 + 3 * depth, Walker, 70);
        for (int i = 0; i < w.pack.count; i += 3)
            w.pack[i].kind = Bomber;
        break;
    case Armored:
        eventPack(6 + depth, Heavy, 39);
        break;
    case Infestation:
        eventPack(40 + 4 * depth, Small, 88);
        break;
    case GoldRush:
        w.speed *= 1.14f;
        break;
    default:
        break;
    }
    std::sort(w.pack.begin(), w.pack.end(),
              [](const Arrival &a, const Arrival &b) { return a.behind < b.behind; });
    if (!w.event && w.packs >= 2) {
        // Preserve bombers and heavies. Spread specialists across the pack depth.
        constexpr Kind roles[] = {Splitter, Volatile, Shield, Leaper, Medic};
        constexpr Kind support[] = {Shield, Leaper, Medic};
        int count = std::clamp(density + int(w.packs % 2 == 0), 1, 3);
        Kind first = w.packs % 15 == 0 ? Golden : roles[(w.packs - 2) % 5];
        int next = w.packs % 3;
        for (int i = 0; i < count; ++i) {
            if (support[next % 3] == first)
                ++next;
            Kind role = i ? support[next++ % 3] : first;
            for (int j = i * w.pack.count / count; j < w.pack.count; ++j) {
                auto &p = w.pack[j];
                if (p.kind == Walker || p.kind == Runner) {
                    p.kind = role;
                    break;
                }
            }
        }
    }
    float length = w.pack[w.pack.count - 1].behind - w.pack[0].behind;
    // Retain the previous minimum spacing so smaller packs do not spawn faster.
    const int spacingRows = baseRows + std::min(5, w.level / 2);
    w.spawn +=
        std::max(29.f * spacingRows, length) / w.speed + std::max(.28f, 1.35f - .13f * w.level);
}

void Game::advanceWave() {
    auto &w = waves;
    if (boss.active())
        return;
    // Reserve room for all three targets before starting a boss wave.
    if (Boss::due(w.level + 1) && w.elapsed + step >= 20 &&
        enemies.count > int(enemies.data.size()) - 3)
        return;
    if (eventWave(w.level + 1) && w.elapsed >= 17 && !w.upcoming) {
        // Draw uniformly without repeating the preceding event.
        int pick = 1 + random(w.lastEvent ? 6 : 7);
        if (w.lastEvent && pick >= w.lastEvent)
            ++pick;
        w.upcoming = Event(pick);
    }
    if ((w.elapsed += step) >= 20) {
        if (w.event || w.upcoming || Boss::due(w.level + 1)) {
            w.cursor = w.pack.count = 0;
            w.spawn = 0;
            w.event = w.upcoming;
            if (w.event)
                w.lastEvent = w.event;
            w.upcoming = Ordinary;
            ambush = {};
            if (w.event == SideRush)
                ambush.delay = 0;
            chestDelay = w.event == GoldRush ? .5f : 5.5f;
        }
        w.elapsed -= 20;
        ++w.level;
        record().wave = std::max(record().wave, w.level);
        if (Boss::due(w.level)) {
            beginBoss();
            return;
        }
    }
    if (w.event == SideRush)
        return;
    w.spawn -= step;
    if (w.cursor == w.pack.count && w.spawn <= 0) {
        planPack(*this);
        placeObject();
        w.travel = w.pack[0].behind;
    }
    w.travel += w.speed * step;
    while (w.cursor < w.pack.count && w.pack[w.cursor].behind <= w.travel) {
        auto p = w.pack[w.cursor++];
        float px = laneMode ? 35 + (p.x - 35) * .72f : p.x;
        spawnZombie(px, 48 + w.travel - p.behind, p.kind, w.speed);
    }
}

int Game::scaledHealth(int base, bool zombie) const {
    // Ease the acceleration after wave 31 without a jump in health or slope.
    constexpr float classic[] = {.65f, 1.f, 1.45f};
    constexpr float lanePressure[] = {.24f, .32f, .43f};
    const float w = waves.level - 1;
    const float late = std::max(0.f, w - 30);
    const auto &pressure = laneMode ? lanePressure : classic;
    const float ramp = .15f * w + .011f * w * w - .007f * late * late;
    auto hp = [&](int d) { return int(std::min(1.e7f, base * (1 + pressure[d] * ramp))); };
    int life = hp(difficulty);
    if (!zombie || difficulty != 1)
        return life;
    // Ramp to +25% by wave five, keeping Normal below Hard where the curves
    // are still close. Road object damage and boss durability use separate rules.
    int bonus = (life * std::min(waves.level - 1, 4) + 8) / 16;
    return life + std::min(bonus, std::max(0, hp(2) - life - 1));
}
void Game::placeObject() {
    if (prop.hits || waves.packs % 3 != 1)
        return;
    auto front = waves.pack[0];
    float px = laneMode ? 35 + (front.x - 35) * .72f : front.x;
    Prop kind = Prop(objects++ % 5);
    int hits = kind == Car ? 5 : 1;
    prop = {kind, std::clamp(px, 64.f, laneMode ? 222.f : 296.f), 90, 0, hits};
}
void Game::scrollRoad() {
    // Keep the road phase bounded so long runs retain subpixel precision.
    constexpr float distance = roadSpeed * step;
    roadOffset += distance;
    if (roadOffset >= roadPeriod)
        roadOffset -= roadPeriod;
    if (crate.hits) {
        crate.y += distance;
        if (crate.y > height + 18)
            crate.hits = 0;
    }
    for (auto &chest : chests) {
        if (!chest.hits)
            continue;
        chest.y += distance;
        if (chest.y > height + 35)
            chest.hits = 0;
    }
    if (prop.hits) {
        prop.flash -= step;
        prop.y += distance;
        if (prop.y > height + 20)
            prop.hits = 0;
    }
    for (int i = puddles.count - 1; i >= 0; --i) {
        auto &p = puddles[i];
        p.y += distance;
        p.grace -= step;
        if (p.y > height + 20)
            puddles.erase(i);
    }
}
void Game::spawnZombie(float px, float py, Kind kind, float speed, float entryX) {
    // Indexed by Kind. Golden carriers and leapers separate from their packs.
    constexpr int vitality[] = {17, 10, 62, 12, 6, 9, 14, 54, 13, 16, 14, 12};
    static_assert(std::size(vitality) == Golden + 1);
    int life = scaledHealth(vitality[kind], true);
    float r = kind == Heavy    ? 14.f
              : kind == Shield ? 12.f
              : kind == Runner ? 8.f
              : kind == Small  ? 6.f
                               : 10.f;
    if (kind == Golden)
        speed *= 1.5f;
    enemies.add({px, py, r, speed, 0, life, life, kind, ++serial, entryX});
}

void Game::flank() {
    if (waves.event && waves.event != SideRush)
        return;
    bool raid = waves.event == SideRush;
    auto &a = ambush;
    a.open -= step;
    if ((a.delay -= step) > 0)
        return;
    if (!a.pending) {
        a.side = random(2) ? 1 : -1;
        a.both = waves.level >= 3 && random(laneMode ? 20 : 10) <= difficulty;
        a.pending = raid ? 10 : std::min(5, 2 + waves.level / 3);
        a.delay = .85f;
        return;
    }
    auto enter = [&](int side) {
        float exit = 180 + side * (114 - random(64));
        spawnZombie(180 + side * 168, doorY(side), Walker, 74 + std::min(56, waves.level * 4),
                    exit);
    };
    enter(a.side);
    if (a.both)
        enter(-a.side);
    a.open = .45f;
    a.delay = --a.pending ? (raid ? .14f : .32f)
              : raid
                  ? .38f
                  : std::max((laneMode ? 3.5f : 3.f) - .5f * difficulty, 6.f - waves.level * .25f);
}
void Game::hurt(int loss) {
    if (immune > 0)
        return;
    if (armor) {
        --armor;
        immune = .62f;
        burst(x, line(), 18, 0x55e6ef);
        cues |= Upgrade;
        return;
    }
    wounded = true;
    hp = std::max(0, hp - loss);
    immune = .62f;
    shake = .2f;
    cues |= Hurt;
    if (!hp)
        screen = Screen::Lost;
}
void Game::moveEnemies() {
    int destroyed = 0;
    goldTime -= step;
    for (const auto &p : puddles)
        if (p.grace <= 0 && std::abs(p.x - x) < 31 && std::abs(p.y - line()) < 20)
            hurt(10);
    for (int i = enemies.count - 1; i >= 0; --i) {
        auto &z = enemies[i];
        if (z.hp <= 0) {
            Zombie dead = z;
            enemies.erase(i);
            if (dead.type >= BossLeft)
                destroyed |= 1 << (dead.type - BossLeft);
            // Children enter after grid queries and cannot split again.
            if (dead.type == Splitter && dead.y < line() - 45 &&
                enemies.count + 2 <= int(enemies.data.size()) - int(boss.active()))
                for (int side : {-1, 1})
                    spawnZombie(std::clamp(dead.x + side * 12, 32.f, 328.f), dead.y, Small,
                                dead.speed * 1.25f);
            continue;
        }
        if (z.type >= BossLeft)
            continue;
        z.previousX = z.x;
        z.previousY = z.y;
        bool blocked = prop.hits && prop.type == Barricade &&
                       std::abs(z.x - prop.x) < prop.width() + z.r && z.y <= prop.y &&
                       z.y + z.r + 6 + roadSpeed * step >= prop.y;
        z.healed -= step;
        z.flash -= step;
        const float stride = z.chill ? step * .55f : step;
        if (z.chill)
            --z.chill;
        if ((z.stun -= step) > 0)
            continue;
        if (blocked) {
            // Carry the stopped pack with the pavement through the player's vault.
            z.y = std::min(z.y + z.speed * stride, prop.y - z.r - 6);
            continue;
        }
        if (z.type == Leaper && z.ability >= 0 && z.y >= line() - 205 && z.y >= 100) {
            if (z.ability == 0) {
                z.aim = x;
                z.ability = 1;
            }
            z.ability -= step;
            if (z.ability > .3f)
                continue;
            float t = step / std::max(step, z.ability + step);
            z.x += (z.aim - z.x) * t;
            z.y += (line() - z.y) * t;
            if (z.ability <= step * .1f)
                z.ability = -1;
        } else if (z.entryX != 0) {
            float delta = z.entryX - z.x;
            z.x += std::clamp(delta, -105 * stride, 105 * stride);
            if (std::abs(delta) <= 105 * stride)
                z.entryX = 0;
            z.y += 39 * stride;
        } else
            z.y += z.speed * stride;
        float dx = x - z.x, dy = line() - z.y;
        if (z.type != Leaper && dy < (laneMode ? 210 : 134) + 16 * difficulty && dy > 0)
            z.x += std::clamp(dx, -60.f, 60.f) * stride * .72f;
        if (dx * dx + dy * dy < (z.r + 12) * (z.r + 12)) {
            hurt(z.type == Heavy ? 30 : z.type == Small ? 8 : 15);
            enemies.erase(i);
        } else if (z.y > height + 22)
            enemies.erase(i);
    }
    if (destroyed)
        resolveBoss(destroyed);
}
} // namespace mile
