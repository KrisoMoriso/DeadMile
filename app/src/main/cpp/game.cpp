#include "game.h"
#include <cmath>

namespace mile {
static uint32_t next(uint32_t &s) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}
int Game::random(int n) { return next(seed) % n; }

void Game::start() {
    x = target = 180;
    time = cool = immune = shake = bonus = 0;
    hp = 100;
    score = serial = cues = 0;
    gateY = -100;
    gateDelay = 2;
    selected = -1;
    record().wave = std::max(record().wave, 1);
    gun = {};
    crate = {};
    chest = {};
    runCoins = 0;
    streak = 0;
    streakTime = 0;
    rings.count = 0;
    waves = {};
    lane = {};
    if (laneMode)
        lane.priceTarget(gun, waves.level);
    ambush = {};
    enemies.count = bullets.count = sparks.count = numbers.count = 0;
    screen = Screen::Play;
}
void Game::drag(float dx) {
    if (screen == Screen::Play)
        target = std::clamp(target + dx * 1.24f, 35.f, 325.f);
}
void Game::tap(float px, float py) {
    float y = py - center();
    auto button = [&](int dy) { return std::abs(y - dy) < 24 && std::abs(px - 180) < 127; };
#ifndef NDEBUG
    if (px < 78 && py < 65) {
        stats = !stats;
        return;
    }
#endif
    switch (screen) {
    case Screen::Play:
        if (px > 304 && py < 76)
            screen = Screen::Pause;
        break;
    case Screen::Home:
        if (button(55)) {
            difficulty = std::clamp(int((px - 54) / 84), 0, 2);
        } else if (button(112) || button(169)) {
            laneMode = button(169);
            start();
        } else if (button(226) && px < 180) {
            screen = Screen::Shop;
            weaponTab = false;
            preview = color;
        } else if (button(226)) {
            previous = screen;
            screen = Screen::Settings;
        }
        break;
    case Screen::Lost:
    case Screen::Pause:
        if (button(65)) {
            if (screen == Screen::Pause)
                screen = Screen::Play;
            else
                start();
        } else if (button(124)) {
            previous = screen;
            screen = Screen::Settings;
        } else if (button(183))
            screen = Screen::Home;
        break;
    case Screen::Shop:
        if (std::abs(y + 113) < 21 && std::abs(px - 180) < 151) {
            weaponTab = px >= 180;
            preview = equipped();
        }
        for (int i = 0; i < int(catalog().size()); ++i)
            if (std::abs(px - shopX(i)) < 74 && std::abs(y - shopY(i)) < 26)
                preview = i;
        if (button(177))
            equipPreview();
        if (button(234))
            screen = Screen::Home;
        break;
    case Screen::Settings:
        if (button(-65))
            sound = !sound;
        if (button(-6))
            effects = !effects;
        if (button(53))
            fps = fps == 60 ? 120 : fps == 120 ? 30 : 60;
        if (button(136))
            screen = previous;
        break;
    }
}
void Game::equipPreview() {
    if (!unlocked(preview)) {
        int price = catalog()[preview].price;
        if (wallet < price)
            return;
        wallet -= price;
        (weaponTab ? ownedWeapons : owned) |= 1 << preview;
    }
    (weaponTab ? weaponSkin : color) = preview;
}
bool Weapon::available(int i) const {
    switch (i) {
    case 1:
    case 6:
        return rate < 26;
    case 2:
        return pellets < maxPermanentShots;
    case 3:
        return speed < 1150;
    case 4:
        return pierce < 6;
    case 5:
        return rate > 4;
    default:
        return true;
    }
}
void Weapon::apply(int i) {
    if (i == 2 && !available(i))
        return;
    ++upgrades;
    constexpr float scale[] = {1.3f, 1, .85f, 1.10f, 1, 1.65f, .85f, 1};
    damage = std::clamp(int(damage * scale[i] + .5f), 2, 999999);
    if (i == 1 || i == 6)
        rate = std::min(32.f, rate * (i == 1 ? 1.25f : 1.50f));
    if (i == 2)
        ++pellets;
    if (i == 3)
        speed *= 1.3f;
    if (i == 4)
        ++pierce;
    if (i == 5)
        rate *= .8f;
}
void Game::gates() {
    if (gateDelay > 0) {
        gateDelay -= step;
        if (gateDelay > 0)
            return;
        auto roll = [&](int avoid) {
            int id;
            do {
                id = random(hp <= 75 ? 8 : 7);
            } while (id == avoid || !gun.available(id));
            return id;
        };
        left = selected < 0 ? 2 : roll(-1);
        right = selected < 0 ? 0 : roll(left);
        gateY = 48;
    }
    gateY += step * (line() - 48) / 3.3f;
    if (gateY >= line()) {
        grant(x < 180 ? left : right);
        gateY = -100;
        gateDelay = 4.5f;
    }
}
void Game::grant(int id) {
    selected = id;
    if (id == 7)
        hp = std::min(100, hp + 25);
    else
        gun.apply(id);
    bonus = 1.1f;
    cues |= Upgrade;
    burst(x, line(), 22, 0x55edff);
}

void Game::hitLane() {
    lane.flash = .07f;
    burst(lane.x, laneY() + 21, 3, 0xffc457);
    if (--lane.remaining)
        return;
    grant(lane.items[0]);
    burst(lane.x, laneY(), 20, 0x55edff);
    // Keep previews valid even when the previous item fills a stat.
    Weapon preview = gun;
    for (int i = 0; i < 3; ++i) {
        int id = i < 2 ? lane.items[i + 1] : -1;
        if (id < 0 || !preview.available(id)) {
            int choices[5], n = 0;
            for (int k = 0; k < 5; ++k)
                if (preview.available(k) && (!i || k != lane.items[i - 1]))
                    choices[n++] = k;
            id = n ? choices[random(n)] : 0;
        }
        lane.items[i] = id;
        preview.apply(id);
    }
    lane.priceTarget(gun, waves.level);
}

void UpgradeLane::priceTarget(const Weapon &gun, int wave) {
    // Lock the cost when the target reaches the front, even if a wave ends mid-target.
    const float seconds = 2.5f + .4f * (wave - 1);
    remaining = cost = int(std::ceil(gun.rate * gun.pellets * seconds));
}

// Sample a whole crowd once. Only move zombies into the active pool as they enter.
static void planPack(Game &game) {
    auto &w = game.waves;
    if (w.packs)
        w.shape = Formation((int(w.shape) + 1 + game.random(3)) % 4);
    w.speed = (w.shape == Rush ? 102.f : 62.f) + std::min(w.level * 4, 84) + 6 * game.difficulty;
    int depth = std::min(5, w.level / 2);
    int rows = (w.shape == Cluster     ? 5
                : w.shape == SplitPack ? 2
                : w.shape == Rush      ? 4
                                       : 3) +
               depth;
    w.cursor = w.pack.count = 0;
    float anchor = w.packs++ == 0 ? 102.f : 65.f + game.random(231);
    auto crowd = [&](int count, float center, float limit, int bombers, int heavies) {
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
    switch (w.shape) {
    case Cluster:
        crowd(3 * rows, anchor, 100, 2, heavy);
        break;
    case SplitPack:
        crowd(4 * rows, 98, 60, 1, heavy);
        crowd(5 * rows, 262, 60, 1, 2 * heavy);
        break;
    case Rush:
        crowd(3 * rows, anchor, 90, 1, 0);
        break;
    case Swarm:
        crowd(rows < 5 ? rows * rows : 9 * rows - 20, anchor, 140, 2, heavy);
        break;
    }
    std::sort(w.pack.begin(), w.pack.end(),
              [](const Arrival &a, const Arrival &b) { return a.behind < b.behind; });
    float length = w.pack[w.pack.count - 1].behind - w.pack[0].behind;
    w.spawn += std::max(29.f * rows, length) / w.speed + std::max(.28f, 1.35f - .13f * w.level);
}

void Game::advanceWave() {
    auto &w = waves;
    if ((w.elapsed += step) >= 20) {
        w.elapsed -= 20;
        ++w.level;
        record().wave = std::max(record().wave, w.level);
    }
    w.spawn -= step;
    if (w.cursor == w.pack.count && w.spawn <= 0) {
        planPack(*this);
        w.travel = w.pack[0].behind;
    }
    w.travel += w.speed * step;
    while (w.cursor < w.pack.count && w.pack[w.cursor].behind <= w.travel) {
        auto p = w.pack[w.cursor++];
        float px = laneMode ? 35 + (p.x - 35) * .72f : p.x;
        spawnZombie(px, 48 + w.travel - p.behind, p.kind, w.speed);
    }
}

void Game::spawnZombie(float px, float py, Kind kind, float speed, float entryX) {
    int base = kind == Heavy ? 62 : kind == Runner ? 10 : kind == Bomber ? 12 : 17;
    constexpr float growthRate[] = {1.66f, 1.76f, 1.92f};
    float growth = std::pow(growthRate[difficulty], float(std::min(waves.level - 1, 30)));
    int life = int(std::min(1.e7f, base * growth));
    float r = kind == Heavy ? 14.f : kind == Runner ? 8.f : 10.f;
    enemies.add({px, py, r, speed, 0, life, life, kind, ++serial, entryX});
}

void Game::flank() {
    auto &a = ambush;
    a.open -= step;
    if ((a.delay -= step) > 0)
        return;
    if (!a.pending) {
        a.side = random(2) ? 1 : -1;
        a.pending = std::min(5, 2 + waves.level / 3);
        a.delay = .85f;
        return;
    }
    float exit = 180 + a.side * (114 - random(64));
    spawnZombie(180 + a.side * 168, doorY(a.side), Walker, 74 + std::min(56, waves.level * 4),
                exit);
    a.open = .45f;
    a.delay = --a.pending ? .32f : std::max(3.5f, 7.f - waves.level * .25f);
}
void Game::supply() {
    crate.boost = std::max(0.f, crate.boost - step);
    crate.flash -= step;
    if (!crate.hits) {
        if ((crate.delay -= step) > 0)
            return;
        crate.x = random(2) ? 76 : 284;
        crate.y = 55;
        crate.spread = !crate.spread;
        crate.hits = 3;
        crate.delay = 10;
    }
    crate.y += (line() - 55) * step / 5;
    if (crate.y >= line())
        crate.hits = 0;
}

void Game::dropCoins() {
    auto &c = chest;
    c.flash -= step;
    c.rewardTime -= step;
    if (!c.hits) {
        if ((c.delay -= step) > 0)
            return;
        // A separate predictable route keeps the original horde and gate RNG intact.
        constexpr float route[] = {138, 220, 125, 190};
        c.x = route[(waves.level - 1) % 4];
        c.y = 55;
        c.hits = CoinCrate::required;
        c.reward = chestRewards[difficulty];
        c.delay = 20;
    }
    c.y += (line() - 55) * step / 6;
    c.delay -= step;
    if (c.y >= line())
        c.hits = 0;
}

void Game::kill(Zombie &z) {
    ++streak;
    streakTime = chainWindow;
    int points = z.type == Heavy ? 50 : z.type == Runner ? 15 : z.type == Bomber ? 25 : 10;
    score += points * multiplier();
    cues |= Kill;
    if (z.type == Bomber) {
        cues |= Boom;
        if (effects)
            rings.add({z.x, z.y, .24f});
        shake = std::max(shake, .095f);
        burst(z.x, z.y, 16, 0xff7848);
    } else
        burst(z.x, z.y, 6, 0xbdef64);
}
void Game::fire() {
    if ((cool -= step) > 0)
        return;
    if (!laneMode && enemies.count == 0 && !crate.hits && !chest.hits) {
        cool = 0;
        return;
    }
    cool += 1 / gun.rate;
    cues |= Shot;
    for (int i = 0; i < shotCount(); i++) {
        float lane = i - (shotCount() - 1) * .5f;
        float slope = lane * Weapon::spreadStep;
        float vy = gun.speed / std::sqrt(1 + slope * slope);
        bullets.add({x + lane * 3, line() - 9, vy * slope, -vy, damage(), gun.pierce + 1, {}});
    }
}
void Game::burst(float px, float py, int n, unsigned color) {
    if (!effects)
        return;
    auto velocity = [&]() { return float(int(next(fxSeed) % 191) - 95); };
    for (int i = 0; i < n; ++i)
        sparks.add({px, py, velocity(), velocity(), .28f, color});
}
void Game::collide() {
    // Bucket centers into 40-unit cells. Delay compaction until all shots finish.
    constexpr int cols = 9, rows = 32;
    int heads[cols * rows], links[512];
    std::fill_n(heads, cols * rows, -1);
    auto cell = [](float v, int n) { return std::clamp(int(v / 40), 0, n - 1); };
    for (int i = 0; i < enemies.count; i++) {
        auto &z = enemies[i];
        int k = cell(z.y, rows) * cols + cell(z.x, cols);
        links[i] = heads[k];
        heads[k] = i;
    }
    // Each living -> dead transition can enqueue at most one blast.
    int queue[512], tail = 0;
    auto damageTarget = [&](int index, int amount) {
        auto &z = enemies[index];
        z.hp -= amount;
        z.flash = .085f;
        if (z.hp <= 0) {
            kill(z);
            if (z.type == Bomber)
                queue[tail++] = index;
        } else
            burst(z.x, z.y, 3, 0xffcb58);
    };
    for (int i = bullets.count - 1; i >= 0; --i) {
        auto &b = bullets[i];
        float dx = b.vx * step, dy = b.vy * step;
        float inv = 1 / (dx * dx + dy * dy);
        if (laneMode && b.y >= laneY() + 22 && b.y + dy < laneY() + 22 &&
            std::abs(b.x + dx * ((laneY() + 22 - b.y) / dy) - lane.x) <= lane.halfWidth) {
            hitLane();
            bullets.erase(i);
            continue;
        }
        auto hitsBox = [&](float x, float y, float radius) {
            float u = x - b.x, v = y - b.y;
            float t = std::clamp((u * dx + v * dy) * inv, 0.f, 1.f);
            return std::abs(u - t * dx) < radius && std::abs(v - t * dy) < radius;
        };
        if (chest.hits && hitsBox(chest.x, chest.y, 20)) {
            chest.flash = .08f;
            burst(chest.x, chest.y, 4, 0xffc457);
            if (!--chest.hits) {
                wallet += chest.reward;
                runCoins += chest.reward;
                record().coins = std::max(record().coins, runCoins);
                chest.rewardTime = 1.2f;
                cues |= Upgrade;
                burst(chest.x, chest.y, 24, 0xffdc64);
            }
            bullets.erase(i);
            continue;
        }
        if (crate.hits && hitsBox(crate.x, crate.y, 17)) {
            crate.flash = .08f;
            burst(crate.x, crate.y, 6, 0xffc457);
            if (--crate.hits == 0) {
                crate.boost = 6;
                cues |= Upgrade;
                burst(crate.x, crate.y, 20, 0x55edff);
            }
            bullets.erase(i);
            continue;
        }
        int cx = cell(b.x + dx * .5f, cols), cy = cell(b.y + dy * .5f, rows);
        for (int row = std::max(0, cy - 1); row <= std::min(rows - 1, cy + 1) && b.hits; row++)
            for (int col = std::max(0, cx - 1); col <= std::min(cols - 1, cx + 1) && b.hits; col++)
                for (int j = heads[row * cols + col]; j >= 0 && b.hits; j = links[j]) {
                    auto &z = enemies[j];
                    if (z.hp <= 0 || z.y < 68)
                        continue;
                    float u = z.x - b.x, v = z.y - b.y;
                    float t = std::clamp((u * dx + v * dy) * inv, 0.f, 1.f);
                    u -= t * dx;
                    v -= t * dy;
                    if (u * u + v * v > (z.r + 3) * (z.r + 3))
                        continue;
                    if (std::find(b.ids.begin(), b.ids.end(), z.id) != b.ids.end())
                        continue;
                    b.ids[--b.hits] = z.id;
                    if (effects)
                        numbers.add({z.x, z.y - 13, .45f, b.damage});
                    damageTarget(j, b.damage);
                }
        b.x += dx;
        b.y += dy;
        if (!b.hits || b.y < 0 || b.x < 0 || b.x > 360)
            bullets.erase(i);
    }
    // Reuse the collision grid. Resolve cascades before compacting the pool.
    for (int q = 0; q < tail; q++) {
        auto &source = enemies[queue[q]];
        int top = cell(source.y - blastRadius, rows), bottom = cell(source.y + blastRadius, rows);
        int leftCell = cell(source.x - blastRadius, cols),
            rightCell = cell(source.x + blastRadius, cols);
        for (int row = top; row <= bottom; row++)
            for (int col = leftCell; col <= rightCell; col++)
                for (int j = heads[row * cols + col]; j >= 0; j = links[j]) {
                    auto &z = enemies[j];
                    if (z.hp <= 0)
                        continue;
                    float dx = z.x - source.x, dy = z.y - source.y;
                    if (dx * dx + dy * dy <= blastRadius * blastRadius)
                        damageTarget(j, source.maxHp * 2);
                }
    }
}
void Game::update() {
    if (screen != Screen::Play)
        return;
    time += step;
    immune -= step;
    bonus -= step;
    shake = std::max(0.f, shake - step);
    x = nextX();
    if ((streakTime -= step) <= 0)
        streak = 0;
    for (int i = rings.count - 1; i >= 0; --i)
        if ((rings[i].life -= step) <= 0)
            rings.erase(i);
    advanceWave();
    dropCoins();
    flank();
    if (laneMode)
        lane.flash -= step;
    else {
        supply();
        gates();
    }
    fire();
    collide();
    for (int i = enemies.count - 1; i >= 0; --i) {
        auto &z = enemies[i];
        if (z.hp <= 0) {
            enemies.erase(i);
            continue;
        }
        z.previousX = z.x;
        z.previousY = z.y;
        if (z.entryX != 0) {
            float delta = z.entryX - z.x;
            z.x += std::clamp(delta, -105 * step, 105 * step);
            if (std::abs(delta) <= 105 * step)
                z.entryX = 0;
            z.y += 39 * step;
        } else
            z.y += z.speed * step;
        z.flash -= step;
        float dx = x - z.x, dy = line() - z.y;
        if (dy < (laneMode ? 210 : 134) + 16 * difficulty && dy > 0)
            z.x += std::clamp(dx, -60.f, 60.f) * step * .72f;
        if (dx * dx + dy * dy < (z.r + 12) * (z.r + 12)) {
            if (immune <= 0) {
                hp = std::max(0, hp - (z.type == Heavy ? 30 : 15));
                immune = .62f;
                shake = .2f;
                cues |= Hurt;
                if (!hp)
                    screen = Screen::Lost;
            }
            enemies.erase(i);
        } else if (z.y > height + 22)
            enemies.erase(i);
    }
    if (effects) {
        for (int i = sparks.count - 1; i >= 0; --i) {
            auto &s = sparks[i];
            s.x += s.vx * step;
            s.y += s.vy * step;
            if ((s.life -= step) <= 0)
                sparks.erase(i);
        }
        for (int i = numbers.count - 1; i >= 0; --i) {
            auto &n = numbers[i];
            n.y -= step * 54;
            if ((n.life -= step) <= 0)
                numbers.erase(i);
        }
    } else
        sparks.count = numbers.count = 0;
    record().score = std::max(record().score, score);
}
} // namespace mile