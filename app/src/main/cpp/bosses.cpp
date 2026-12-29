#include "game.h"
#include <cmath>

namespace mile {
// Boss targets participate in the ordinary collision grid, including piercing,
// burns and chain damage. Their pose belongs to the encounter, not enemy AI.
void Game::addBossPart(int type, int health) {
    boss.parts |= 1 << (type - BossLeft);
    float radius = boss.kind == BossKind::Mother ? 24 : 19;
    enemies.add({boss.partX(type), boss.y, radius, 0, 0, health, health, type, ++serial});
}

void Game::beginBoss() {
    boss = {};
    boss.kind = Boss::at(waves.level);
    waves.elapsed = 0;
    // Lock durability at entry. Temporary crate boosts and evolutions are free advantages.
    const float dps = gun.damage * gun.rate * gun.pellets;
    boss.unit = int(dps * (2.5f + .5f * difficulty));
    if (boss.kind == BossKind::Mother)
        addBossPart(BossCore, 3 * boss.unit);
    else {
        addBossPart(BossLeft, boss.unit);
        addBossPart(BossRight, boss.unit);
        if (boss.kind == BossKind::Convoy)
            addBossPart(BossCore, boss.unit);
    }
    cues |= Boom;
}
void Game::releasePack(float px, float py, int count) {
    for (int i = 0; i < count; ++i) {
        float sx = std::clamp(px + random(93) - 46, 32.f, 328.f);
        spawnZombie(sx, py - random(42), Small, 110 + random(36));
    }
}

void Game::updateBoss() {
    auto &b = boss;
    b.previousX = b.x;
    b.previousY = b.y;
    b.tick = (b.tick + 1) % Boss::cycle;
    // Slow ground movement but never change the timing of a telegraphed attack.
    float stride = step;
    for (auto &z : enemies)
        if (z.type >= BossLeft) {
            if (z.stun > 0)
                stride = 0;
            else if (z.chill)
                stride = std::min(stride, .55f * step);
        }
    bool jug = b.kind == BossKind::Juggernaut;
    if (b.tick < Boss::lockOn) {
        if (jug)
            b.x = std::clamp(b.x + std::clamp(x - b.x, -25 * stride, 25 * stride), 86.f, 274.f);
        else if (b.kind == BossKind::Convoy) {
            b.travel += stride;
            b.x = 180 + 80 * std::sin(b.travel * .75f);
        }
    }
    if (b.tick == Boss::lockOn)
        b.aim = jug ? b.x : x;
    if (jug) {
        // Wind up, lunge to the player line and return to the same starting point.
        float travel =
            std::clamp(float(b.tick - Boss::strike) / (Boss::impact - Boss::strike), 0.f, 1.f);
        if (b.tick >= Boss::impact)
            travel = float(Boss::cycle - b.tick) / (Boss::cycle - Boss::impact);
        b.y = 186 + (line() - 186) * travel;
    } else if (b.kind == BossKind::Mother) {
        b.y = std::min(line() - 160, b.y + 11 * stride);
        if (b.tick == 80 || b.tick == 220)
            releasePack(b.x, b.y + 26, 5);
    }
    if (b.tick == (jug ? Boss::impact : Boss::strike)) {
        if (std::abs(x - b.aim) <= b.reach())
            hurt(jug ? 30 : 20);
        if (effects)
            rings.add({b.aim, line(), .24f, b.reach(), 0xff525a});
        shake = std::max(shake, .1f);
        cues |= Boom;
    }
    waves.elapsed += step;
    for (auto &z : enemies)
        if (z.type >= BossLeft) {
            z.previousX = z.x;
            z.previousY = z.y;
            z.x = b.partX(z.type);
            z.y = b.y;
            z.flash -= step;
            z.stun -= step;
            if (z.chill)
                --z.chill;
        }
}

void Game::resolveBoss(int destroyed) {
    auto &b = boss;
    for (int type = BossLeft; type <= BossRight; ++type) {
        if (!(destroyed & (1 << (type - BossLeft))))
            continue;
        float px = b.partX(type);
        if (effects)
            rings.add({px, b.y, .24f, 55});
        burst(px, b.y, 18, 0xffc457);
        if (b.kind == BossKind::Convoy)
            releasePack(px, b.y, 8);
    }
    cues |= Boom;
    shake = .12f;
    b.parts &= ~destroyed;
    if (b.parts)
        return;
    if (b.kind == BossKind::Juggernaut && !(destroyed & Boss::coreMask)) {
        addBossPart(BossCore, b.unit);
        return;
    }
    if (hp <= 0)
        return;
    bank(3 * chestRewards[difficulty]);
    total.bossMask |= 1 << int(b.kind);
    if (!wounded)
        total.cleanWave = std::max<int64_t>(total.cleanWave, waves.level + 1);
    ++armor;
    victory = 2.5f;
    waves.elapsed = 0;
    ++waves.level;
    record().wave = std::max(record().wave, waves.level);
}
} // namespace mile
