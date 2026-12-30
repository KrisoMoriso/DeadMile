#include "game.h"
#include <cmath>
#include <bit>

namespace mile {
static uint32_t next(uint32_t &s) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}
int Game::random(int n) {
    return next(seed) % n;
}

int64_t Game::progress(int i) const {
    switch (i) {
    case 0:
        return total.kills;
    case 1:
        return std::max(records[4].wave, records[5].wave);
    case 2:
        return total.cleanWave;
    case 3:
        return total.streak;
    case 4:
        return total.chain;
    case 5: {
        int best = 0;
        for (auto &r : records)
            best = std::max(best, r.score);
        return best;
    }
    default:
        return std::popcount(uint64_t(total.bossMask));
    }
}
void Game::unlockAwards() {
    for (int i = 0; i < int(std::size(awards)); ++i) {
        const auto &a = awards[i];
        if (!earned(a) && progress(i) >= a.target) {
            (a.weapon ? ownedWeapons : owned) |= 1 << a.index;
            newAwards |= 1 << i;
        }
    }
}
void Game::start() {
    prior = record();
    run = {};
    wounded = false;
    newAwards = 0;
    x = target = 180;
    time = cool = immune = shake = bonus = 0;
    hp = 100;
    score = serial = cues = 0;
    gateY = -100;
    gateDelay = 2;
    selected = -1;
    record().wave = std::max(record().wave, 1);
    gun = {};
    mods = {};
    traces.count = 0;
    crate = {};
    chests = {};
    chestDelay = 5.5f;
    runCoins = 0;
    puddles.count = 0;
    goldTime = 0;
    streak = 0;
    streakTime = 0;
    rings.count = 0;
    waves = {};
    boss = {};
    armor = 0;
    victory = 0;
    reward = {-1, -1};
    roadOffset = 0;
    prop = {};
    objects = 0;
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
    case Screen::Lifetime:
        if (button(178))
            screen = Screen::Awards;
        if (button(235))
            screen = Screen::Home;
        break;
    case Screen::Awards:
        for (int i = 0; i < int(std::size(awards)); ++i) {
            const auto &a = awards[i];
            if (std::abs(y - awardY(i)) < 25 && std::abs(px - 180) < 155 && earned(a))
                (a.weapon ? weaponSkin : color) = a.index;
        }
        if (button(235))
            screen = Screen::Lifetime;
        break;
    case Screen::Evolve:
        for (int i = 0; i < 2; ++i)
            if (std::abs(px - 180) < 152 && std::abs(y - cardY(i)) < 60) {
                if (reward[0] >= 0) {
                    if (reward[i] < 0)
                        break;
                    claimReward(i);
                    break;
                }
                mods.choose(i);
                cues |= Upgrade;
                screen = Screen::Play;
                break;
            }
        break;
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
        } else if (button(226) && px < 138) {
            screen = Screen::Shop;
            weaponTab = false;
            preview = color < 8 ? color : 0;
        } else if (button(226) && px < 222) {
            screen = Screen::Lifetime;
        } else if (button(226)) {
            previous = screen;
            screen = Screen::Settings;
        }
        break;
    case Screen::Lost:
        if (button(163))
            start();
        else if (button(222) && px < 180) {
            previous = screen;
            screen = Screen::Settings;
        } else if (button(222))
            screen = Screen::Home;
        break;
    case Screen::Pause:
        if (button(65)) {
            screen = reward[0] >= 0 || gun.tier() > mods.taken + 2 ? Screen::Evolve : Screen::Play;
        } else if (button(124)) {
            previous = screen;
            screen = Screen::Settings;
        } else if (button(183))
            screen = Screen::Home;
        break;
    case Screen::Shop:
        if (std::abs(y + 113) < 21 && std::abs(px - 180) < 151) {
            weaponTab = px >= 180;
            preview = equipped() < 8 ? equipped() : 0;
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
    case 0:
        return damage < maxDamage;
    case 1:
        return rate < maxRate;
    case 2:
        return pellets < maxPermanentShots;
    case 3:
        return speed < maxSpeed && damage < maxDamage;
    case 4:
        return pierce < maxPierce;
    // Trade-offs need room for the full advertised benefit.
    case 5:
        return rate > 4 && damage <= maxDamage - 3;
    case 6:
        return rate <= maxRate - 1;
    default:
        return false;
    }
}
void Weapon::apply(int i) {
    if (!available(i))
        return;
    ++upgrades;
    constexpr float gain[] = {1, 0, -1, .5f, 0, 3, -1};
    damage = std::clamp(damage + gain[i], 2.f, maxDamage);
    if (i == 1 || i == 6)
        rate = std::min(maxRate, rate + (i == 1 ? .5f : 1.f));
    if (i == 2)
        ++pellets;
    if (i == 3)
        speed = std::min(maxSpeed, speed + 85);
    if (i == 4)
        ++pierce;
    if (i == 5)
        rate -= .5f;
}

int Game::rollUpgrade(const Weapon &weapon, int avoid, bool positiveOnly) {
    int choices[8], n = 0;
    for (int i = 0; i < (positiveOnly ? 5 : 8); ++i) {
        if (i == avoid || (positiveOnly && i == 2))
            continue;
        if (i == 7 ? hp <= 75 : weapon.available(i))
            choices[n++] = i;
    }
    return n ? choices[random(n)] : -1;
}

void Game::offerReward() {
    reward[0] = rollUpgrade(gun, -1, true);
    reward[1] = rollUpgrade(gun, reward[0], true);
    if (reward[0] >= 0)
        screen = Screen::Evolve;
}

void Game::claimReward(int i) {
    grant(reward[i]);
    reward = {-1, -1};
    if (laneMode)
        refreshLane();
    else if (gateY > 0) {
        // A frozen gate may have become obsolete during the boss fight.
        if (left != 7 && !gun.available(left))
            left = rollUpgrade(gun, right, false);
        if (right != 7 && !gun.available(right))
            right = rollUpgrade(gun, left, false);
        if (left < 0)
            std::swap(left, right);
        if (left < 0) {
            gateY = -100;
            gateDelay = 4.5f;
        }
    }
    screen = Screen::Play;
    checkEvolution();
}

void Game::gates() {
    if (gateDelay > 0) {
        gateDelay -= step;
        if (gateDelay > 0)
            return;
        left = selected < 0 ? 2 : rollUpgrade(gun, -1, false);
        if (left < 0) {
            gateDelay = 4.5f;
            return;
        }
        right = selected < 0 ? 0 : rollUpgrade(gun, left, false);
        gateY = 48;
    }
    gateY += step * (line() - 48) / 3.3f;
    if (gateY >= line()) {
        grant(x < 180 || right < 0 ? left : right);
        gateY = -100;
        gateDelay = 4.5f;
    }
}
void Game::grant(int id) {
    selected = id;
    if (id == 7)
        hp = std::min(100, hp + medkitHeal[difficulty]);
    else
        gun.apply(id);
    bonus = 1.1f;
    cues |= Upgrade;
    burst(x, line(), 22, 0x55edff);
}

void Game::hitLane() {
    if (lane.items[0] < 0)
        return;
    lane.flash = .07f;
    burst(lane.x, laneY() + 21, 3, 0xffc457);
    if (--lane.remaining)
        return;
    grant(lane.items[0]);
    burst(lane.x, laneY(), 20, 0x55edff);
    lane.items = {lane.items[1], lane.items[2], -1};
    refreshLane();
    lane.priceTarget(gun, waves.level);
}

void Game::refreshLane() {
    // Simulate each purchase, including one that would fill the last stat.
    Weapon preview = gun;
    int previousId = -1;
    for (int &id : lane.items) {
        if (!preview.available(id) || id == previousId) {
            int choices[5], n = 0;
            for (int k = 0; k < 5; ++k)
                if (preview.available(k) && k != previousId)
                    choices[n++] = k;
            id = n ? choices[random(n)] : previousId;
        }
        if (!preview.available(id))
            id = -1;
        preview.apply(id);
        previousId = id;
    }
}

void UpgradeLane::priceTarget(const Weapon &gun, int wave) {
    // Lock the cost when the target reaches the front, even if a wave ends mid-target.
    const float seconds = std::min(5.f, 2.5f + .2f * (wave - 1));
    remaining = cost = int(std::ceil(gun.rate * gun.pellets * seconds));
}

int Weapon::crateHits(bool coins) const {
    // Lock the cost at spawn. Temporary boosts can help open the next crate.
    return std::max(coins ? 6 : 3, int(std::ceil(rate * pellets * (coins ? 1.5f : .5f))));
}

void Game::supply() {
    crate.boost = std::max(0.f, crate.boost - step);
    crate.flash -= step;
    if (boss.active())
        return;
    if (!crate.hits || crate.y >= line()) {
        if ((crate.delay -= step) > 0)
            return;
        crate.x = random(2) ? 53 : 307;
        crate.y = 55;
        // Road-fixed objects would overlap for their entire trip. Mirror the newer one.
        for (const auto &chest : chests)
            if (chest.hits && chest.y - crate.y < 55 && std::abs(crate.x - chest.x) < 42)
                crate.x = 360 - crate.x;
        crate.spread = !crate.spread;
        crate.hits = crate.required = gun.crateHits(false);
        crate.delay = 10;
    }
}

bool Game::hasChest() const {
    for (const auto &c : chests)
        if (c.hits && c.y < line())
            return true;
    return false;
}
void Game::dropCoins() {
    for (auto &c : chests) {
        c.flash -= step;
        c.rewardTime -= step;
    }
    if (boss.active() || (chestDelay -= step) > 0)
        return;
    for (auto &c : chests) {
        if (c.hits || c.rewardTime > 0)
            continue;
        // Include the shoulders so sweeping the main crowd misses some chests.
        constexpr float classicRoute[] = {106, 304, 56, 254};
        constexpr float laneRoute[] = {138, 220, 125, 190};
        const auto &route = laneMode ? laneRoute : classicRoute;
        int offset = waves.event == GoldRush ? int(waves.elapsed / 6.6f) : 0;
        c.x = route[(waves.level - 1 + offset) % 4];
        c.y = 55;
        if (crate.hits && crate.y - c.y < 55 && std::abs(crate.x - c.x) < 42)
            c.x = 360 - c.x;
        c.hits = c.required = gun.crateHits(true);
        c.reward = chestRewards[difficulty];
        chestDelay += waves.event == GoldRush ? 6.6f : 20;
        break;
    }
}

void Game::bank(int amount) {
    total.coins += amount;
    run.coins += amount;
    wallet += amount;
    runCoins += amount;
    record().coins = std::max(record().coins, runCoins);
    cues |= Upgrade;
}
void Game::kill(Zombie &z) {
    if (z.type < BossLeft) {
        ++total.kills;
        ++run.kills;
    }
    if (z.type == Volatile)
        puddles.add({z.x, z.y});
    if (z.type == Golden) {
        bank(1);
        goldX = z.x;
        goldY = z.y;
        goldTime = 1;
    }
    ++streak;
    run.streak = std::max<int64_t>(run.streak, streak);
    total.streak = std::max(total.streak, run.streak);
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
    if (!laneMode && enemies.count == 0 && (!crate.hits || crate.y >= line()) && !hasChest() &&
        (!prop.shootable() || prop.y >= line())) {
        cool = 0;
        return;
    }
    cool += 1 / gun.rate;
    cues |= Shot;
    ++mods.volleys;
    mods.beam = mods.has(Railgun) && mods.volleys % 18 == 0;
    for (int i = 0; i < shotCount(); i++) {
        if (bullets.count == int(bullets.data.size()))
            break;
        ++run.shots;
        ++total.shots;
        float lane = i - (shotCount() - 1) * .5f;
        float slope = lane * Weapon::spreadStep;
        float vy = gun.speed / std::sqrt(1 + slope * slope);
        bool crit = mods.has(Critical) && random(8) == 0;
        bool blast = mods.has(Explosive) && mods.volleys % 10 == 0 && i == shotCount() / 2;
        bullets.add({x + lane * 3,
                     line() - 9,
                     vy * slope,
                     -vy,
                     damage() * (crit ? 3 : 1),
                     gun.pierce + 1,
                     {},
                     crit,
                     blast});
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
        z.guard = -1;
        int k = cell(z.y, rows) * cols + cell(z.x, cols);
        links[i] = heads[k];
        heads[k] = i;
    }
    auto nearby = [&](float x, float y, float radius, auto visit) {
        for (int row = cell(y - radius, rows); row <= cell(y + radius, rows); ++row)
            for (int col = cell(x - radius, cols); col <= cell(x + radius, cols); ++col)
                for (int j = heads[row * cols + col]; j >= 0; j = links[j]) {
                    auto &z = enemies[j];
                    float dx = x - z.x, dy = y - z.y;
                    if (z.hp > 0 && dx * dx + dy * dy <= radius * radius)
                        visit(j);
                }
    };
    for (int i = 0; i < enemies.count; i++) {
        auto &source = enemies[i];
        if (source.hp <= 0 || source.stun > 0 || source.y < 68)
            continue;
        if (source.type == Shield) {
            nearby(source.x, source.y, 76, [&](int j) {
                auto &z = enemies[j];
                if (z.type < BossLeft && z.type != Shield && z.y < source.y &&
                    std::abs(z.x - source.x) < 20)
                    z.guard = i;
            });
        } else if (source.type == Medic && (source.ability -= step) <= 0) {
            source.ability = 1.5f;
            nearby(source.x, source.y, 70, [&](int j) {
                auto &z = enemies[j];
                if (z.type >= BossLeft || z.type == Medic || z.hp == z.maxHp)
                    return;
                z.hp = std::min(z.maxHp, z.hp + std::max(1, z.maxHp / 8));
                z.healed = .3f;
            });
        }
    }
    bool broken = false;
    // Each living -> dead transition can enqueue at most one blast.
    // Keep independent detonations in the same tick separate.
    struct Detonation {
        uint16_t index, root, count;
    };
    Detonation queue[512];
    int tail = 0, root = -1;
    auto damageTarget = [&](int index, int amount) {
        auto &z = enemies[index];
        if (z.type == BossCore && boss.kind == BossKind::Spitter && boss.warning())
            amount *= 2;
        int actual = std::min(amount, z.hp);
        run.damage += actual;
        total.damage += actual;
        z.hp -= amount;
        z.flash = .085f;
        if (z.hp <= 0) {
            kill(z);
            if (z.type == Bomber) {
                int chain = root < 0 ? tail : root;
                queue[tail++] = {uint16_t(index), uint16_t(chain), 0};
                run.chain = std::max<int64_t>(run.chain, ++queue[chain].count);
                total.chain = std::max(total.chain, run.chain);
            }
        } else
            burst(z.x, z.y, 3, 0xffcb58);
        return amount;
    };
    if (mods.has(Fire))
        for (int i = 0; i < enemies.count; ++i) {
            auto &z = enemies[i];
            if (z.hp > 0 && z.burn && --z.burn % 15 == 0)
                damageTarget(i, z.burnDamage);
        }
    if (mods.beam) {
        mods.beam = false;
        float stop = 68;
        for (auto &z : enemies)
            if (z.hp > 0 && z.type == Shield && z.y < line() &&
                std::abs(z.x - x) <= shieldHalfWidth + 4)
                stop = std::max(stop, z.y);
        for (int i = 0; i < enemies.count; ++i) {
            auto &z = enemies[i];
            if (z.hp > 0 && z.y >= stop && z.y < line() &&
                std::abs(z.x - x) <= (z.type == Shield ? shieldHalfWidth : z.r) + 4)
                damageTarget(i, damage() * 3);
        }
        if (effects)
            traces.add({x, line() - 16, x, stop, .14f, true});
    }
    // Secondary effects never trigger another weapon effect or grant crate/Lane hits.
    auto arc = [&](int source, int amount) {
        int first = source;
        for (int hop = 0; hop < 2; ++hop) {
            auto &from = enemies[source];
            int best = -1;
            float distance = 64 * 64;
            nearby(from.x, from.y, 64, [&](int j) {
                auto &z = enemies[j];
                float dx = z.x - from.x, dy = z.y - from.y;
                float d = dx * dx + dy * dy;
                if (j != source && j != first && z.y >= 68 && d < distance) {
                    best = j;
                    distance = d;
                }
            });
            if (best < 0)
                break;
            auto &to = enemies[best];
            if (effects)
                traces.add({from.x, from.y, to.x, to.y, .11f, false});
            damageTarget(best, amount);
            source = best;
        }
    };
    for (int i = bullets.count - 1; i >= 0; --i) {
        auto &b = bullets[i];
        float dx = b.vx * step, dy = b.vy * step;
        float inv = 1 / (dx * dx + dy * dy);
        if (!b.ricochet() && laneMode && lane.items[0] >= 0 && !boss.active() &&
            b.y >= laneY() + 22 && b.y + dy < laneY() + 22 &&
            std::abs(b.x + dx * ((laneY() + 22 - b.y) / dy) - lane.x) <= lane.halfWidth) {
            hitLane();
            bullets.erase(i);
            continue;
        }
        auto hitsBox = [&](float x, float y, float width, float height) {
            float u = x - b.x, v = y - b.y;
            float t = std::clamp((u * dx + v * dy) * inv, 0.f, 1.f);
            return std::abs(u - t * dx) < width && std::abs(v - t * dy) < height;
        };
        if (!b.ricochet()) {
            bool hitChest = false;
            for (auto &chest : chests) {
                if (!chest.hits || chest.y >= line() || !hitsBox(chest.x, chest.y, 20, 20))
                    continue;
                chest.flash = .08f;
                burst(chest.x, chest.y, 4, 0xffc457);
                if (!--chest.hits) {
                    bank(chest.reward);
                    chest.rewardTime = 1.2f;
                    burst(chest.x, chest.y, 24, 0xffdc64);
                }
                hitChest = true;
                break;
            }
            if (hitChest) {
                bullets.erase(i);
                continue;
            }
            if (crate.hits && crate.y < line() && hitsBox(crate.x, crate.y, 17, 17)) {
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
            if (prop.shootable() && prop.y < line() && hitsBox(prop.x, prop.y, prop.width(), 15)) {
                prop.flash = .09f;
                broken = --prop.hits == 0;
                burst(prop.x, prop.y, 5, 0xffcb58);
                bullets.erase(i);
                continue;
            }
        }
        bool deflect = false;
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
                    if (u * u + v * v > (z.r + 3) * (z.r + 3) &&
                        !(z.type == Shield && hitsBox(z.x, z.y + shieldOffset, shieldHalfWidth + 2,
                                                      shieldHalfHeight + 2)))
                        continue;
                    int victim = z.guard >= 0 && enemies[z.guard].hp > 0 ? z.guard : j;
                    auto &target = enemies[victim];
                    if (std::find(b.ids.begin(), b.ids.end(), target.id) != b.ids.end())
                        continue;
                    b.ids[--b.hits] = target.id;
                    if (b.kind == Round::Primary && !b.credited) {
                        b.credited = true;
                        ++run.hits;
                        ++total.hits;
                    }
                    int dealt = damageTarget(victim, b.damage);
                    if (effects)
                        numbers.add({target.x, target.y - 13, .45f, dealt, b.critical});
                    if (b.kind == Round::Primary && mods.active) {
                        if (mods.has(Fire) && target.hp > 0) {
                            if (!target.burn)
                                target.burn = 60;
                            target.burnDamage = std::max(1, b.damage / 4);
                        }
                        if (mods.has(Cryo))
                            target.chill = 90;
                        if (mods.has(Electric) && random(4) == 0)
                            arc(victim, std::max(1, b.damage / 2));
                        if (b.explosive) {
                            b.explosive = false;
                            nearby(target.x, target.y, 64,
                                   [&](int k) { damageTarget(k, b.damage); });
                            if (effects)
                                rings.add({target.x, target.y, .24f, 64, 0xff7848});
                            cues |= Boom;
                        }
                        deflect = mods.has(Ricochet) && !b.hits && target.type != Shield;
                    }
                    // Even a lethal shot stops at the plate, including redirected hits.
                    if (target.type == Shield)
                        b.hits = 0;
                }
        b.x += dx;
        b.y += dy;
        if (deflect) {
            // Reuse the spent round, retaining its hit history to avoid hitting twice.
            b.kind = Round::Deflected;
            b.hits = 1;
            b.vx = b.x < 180 ? -410 : 410;
            b.vy = -320;
            b.damage = std::max(1, b.damage / 2);
            b.critical = false;
        }
        if (b.kind == Round::Deflected && (b.x < 24 || b.x > 336)) {
            b.kind = Round::Reflected;
            b.x = std::clamp(b.x, 24.f, 336.f);
            b.vx = -b.vx;
        }
        if (!b.hits || b.y < 0 || b.y > height || b.x < 0 || b.x > 360)
            bullets.erase(i);
    }
    // Emit secondary shots only after iterating the bullet pool.
    if (broken) {
        float px = prop.x, py = prop.y;
        if (prop.type == Ammo) {
            for (int i = 0; i < 24; i++) {
                float angle = i * 6.2831853f / 24;
                bullets.add({px,
                             py,
                             440 * std::cos(angle),
                             440 * std::sin(angle),
                             scaledHealth(20),
                             2,
                             {},
                             false,
                             false,
                             Round::AmmoBox});
            }
            cues |= Shot;
        } else {
            bool stun = prop.type == Transformer;
            float radius = prop.type == Car ? 128 : 96;
            int force = scaledHealth(prop.type == Car ? 80 : 38);
            nearby(px, py, radius, [&](int i) {
                if (stun)
                    enemies[i].stun = 2;
                else
                    damageTarget(i, force);
            });
            if (effects)
                rings.add({px, py, .24f, radius, stun ? 0x55e6efu : 0xffc457u});
            cues |= Boom;
            shake = std::max(shake, .12f);
        }
    }
    // Reuse the collision grid. Resolve cascades before compacting the pool.
    for (int q = 0; q < tail; q++) {
        root = queue[q].root;
        auto &source = enemies[queue[q].index];
        nearby(source.x, source.y, blastRadius, [&](int j) { damageTarget(j, source.maxHp * 2); });
    }
}
void Game::update() {
    if (screen != Screen::Play)
        return;
    ++run.ticks;
    time = float(run.ticks) * step;
    ++total.ticks;
    int oldWave = waves.level, oldScore = score;
    victory -= step;
    for (int i = traces.count - 1; i >= 0; --i)
        if (!effects || (traces[i].life -= step) <= 0)
            traces.erase(i);
    immune -= step;
    bonus -= step;
    shake = std::max(0.f, shake - step);
    x = nextX();
    if ((streakTime -= step) <= 0)
        streak = 0;
    for (int i = rings.count - 1; i >= 0; --i)
        if ((rings[i].life -= step) <= 0)
            rings.erase(i);
    scrollRoad();
    advanceWave();
    if (!wounded)
        total.cleanWave = std::max<int64_t>(total.cleanWave, waves.level);
    dropCoins();
    if (!boss.active())
        flank();
    if (!laneMode)
        supply();
    if (boss.active()) {
        updateBoss();
    } else {
        if (laneMode)
            lane.flash -= step;
        else
            gates();
    }
    fire();
    collide();
    moveEnemies();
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
    if (oldWave != waves.level || oldScore != score)
        unlockAwards();
    checkEvolution();
}

void Game::checkEvolution() {
    if (screen == Screen::Play && gun.tier() > mods.taken + 2) {
        // Draw without replacement. Chosen abilities occupy the front of the deck.
        int first = mods.taken * 2;
        for (int i = first; i < first + 2; ++i)
            std::swap(mods.deck[i], mods.deck[i + random(EvolutionCount - i)]);
        screen = Screen::Evolve;
    }
}
} // namespace mile
