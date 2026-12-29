#include "game.h"
#include <cmath>
#include <bit>

namespace mile {
// Only the delay before targeting changes. Never shorten a visible warning.
int Boss::recoverySkip() const {
    int extra = 0;
    if (kind == BossKind::Spitter)
        extra = 30 * (std::popcount(unsigned(parts)) - 2);
    if (kind == BossKind::Twins)
        extra = enraged() ? 116 : 60;
    if (kind == BossKind::Behemoth)
        extra = heart ? 104 : 24 * (3 - std::popcount(unsigned(parts)));
    return std::min(132, haste + extra);
}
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
    boss.haste = std::min(60, ((waves.level - 10) / 30) * 12);
    if (boss.kind == BossKind::Juggernaut)
        boss.width = 61;
    waves.elapsed = 0;
    // Lock durability at entry. Temporary crate boosts and evolutions are free advantages.
    const float dps = gun.damage * gun.rate * gun.pellets;
    boss.unit = int(dps * (2.5f + .5f * difficulty));
    if (boss.kind == BossKind::Spitter) {
        addBossPart(BossLeft, boss.unit / 2);
        addBossPart(BossRight, boss.unit / 2);
        addBossPart(BossCore, 3 * boss.unit);
    } else if (boss.kind == BossKind::Twins) {
        addBossPart(BossLeft, boss.unit * 3 / 2);
        addBossPart(BossRight, boss.unit * 3 / 2);
    } else if (boss.kind == BossKind::Behemoth) {
        for (int type = BossLeft; type <= BossRight; ++type)
            addBossPart(type, boss.unit);
    } else if (boss.kind == BossKind::Mother)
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
    if (b.rageDelay && --b.rageDelay == 0)
        b.tick = b.recoverySkip();
    if (!b.rageDelay && ++b.tick >= Boss::cycle) {
        b.tick = b.recoverySkip();
        if (b.kind == BossKind::Twins && b.parts == 5)
            b.attacker = b.attacker == BossLeft ? BossRight : BossLeft;
    }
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
        else if (b.kind == BossKind::Twins) {
            float delta = x - b.partX(b.attacker);
            float speed = b.enraged() ? 265 : 110;
            b.x += std::clamp(delta, -speed * stride, speed * stride);
            if (b.parts == 5)
                b.x = std::clamp(b.x, 123.f, 237.f);
        } else if (b.kind == BossKind::Convoy) {
            b.travel += stride;
            b.x = 180 + 80 * std::sin(b.travel * .75f);
        }
    }
    if (b.tick == Boss::lockOn) {
        b.aim = jug ? b.x : b.kind == BossKind::Twins ? b.partX(b.attacker) : x;
        if (b.kind == BossKind::Behemoth) {
            int broken = 3 - std::popcount(unsigned(b.parts));
            b.slams = b.heart ? 3 : broken == 0 ? 1 : 2;
            b.width = b.heart ? 32 : broken == 0 ? 44 : broken == 1 ? 26 : 36;
        }
    }
    if (b.charging()) {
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
    if (b.tick == (b.charging() ? Boss::impact : Boss::strike)) {
        if (b.kind == BossKind::Spitter) {
            puddles.add({b.aim, line() - 70});
            for (int s : {-1, 1})
                if (b.parts & (s < 0 ? 1 : 4))
                    puddles.add({std::clamp(b.aim + s * 71, 35.f, 325.f), line() - 128});
        } else
            for (int i = 0; i < b.slams; ++i) {
                float hit = b.strikeX(i);
                if (std::abs(x - hit) <= b.reach())
                    hurt(jug ? 30 : 20);
                if (effects)
                    rings.add({hit, line(), .24f, b.reach(), 0xff525a});
            }
        shake = std::max(shake, .1f);
        cues |= Boom;
    }
    waves.elapsed += step;
    for (auto &z : enemies)
        if (z.type >= BossLeft) {
            z.previousX = z.x;
            z.previousY = z.y;
            z.x = b.partX(z.type);
            z.y = b.partY(z.type);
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
            rings.add({px, b.partY(type), .24f, 55});
        burst(px, b.partY(type), 18, 0xffc457);
        if (b.kind == BossKind::Convoy)
            releasePack(px, b.y, 8);
    }
    cues |= Boom;
    shake = .12f;
    b.parts &= ~destroyed;
    if (b.kind == BossKind::Spitter && (destroyed & Boss::coreMask)) {
        for (int i = enemies.count - 1; i >= 0; --i)
            if (enemies[i].type >= BossLeft)
                enemies.erase(i);
        b.parts = 0;
    }
    if (b.kind == BossKind::Twins && b.parts) {
        b.attacker = b.parts == 1 ? BossLeft : BossRight;
        b.rageDelay = 90;
        b.tick = 0;
        b.y = 186;
    }
    if (b.parts)
        return;
    if (b.kind == BossKind::Behemoth && !b.heart) {
        b.heart = true;
        b.tick = b.recoverySkip();
        addBossPart(BossCore, b.unit);
        return;
    }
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
