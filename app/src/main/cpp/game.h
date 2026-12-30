#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

namespace mile {
constexpr float step = 1.f / 60;
enum class Screen { Home, Play, Pause, Lost, Settings, Shop, Evolve, Lifetime, Awards };
enum Cue { Shot = 1, Kill = 2, Hurt = 4, Upgrade = 8, Boom = 16 };
template <class T, int N> struct Pool {
    std::array<T, N> data;
    int count = 0;
    T *begin() { return data.data(); }
    T *end() { return begin() + count; }
    T &operator[](int i) { return data[i]; }
    void add(T v) {
        if (count < N)
            data[count++] = v;
    }
    void erase(int i) { data[i] = data[--count]; }
};
enum Kind {
    Walker,
    Runner,
    Heavy,
    Bomber,
    Small,
    Frail,
    Splitter,
    Shield,
    Leaper,
    Medic,
    Volatile,
    Golden,
    BossLeft,
    BossCore,
    BossRight
};
// Values are saved as achievement bits. Keep the original three in order.
enum class BossKind { Juggernaut, Mother, Convoy, Spitter, Twins, Behemoth };
inline constexpr const char *bossNames[] = {"JUGGERNAUT",  "THE MOTHER", "THE CONVOY",
                                            "THE SPITTER", "THE TWINS",  "BEHEMOTH"};
inline constexpr bool eventWave(int wave) {
    return wave == 5 || (wave >= 12 && wave % 5 == 2);
}
struct Boss {
    static constexpr int lockOn = 150, windup = 72, strike = lockOn + windup, impact = strike + 24,
                         cycle = impact + 36;
    static constexpr int coreMask = 1 << (BossCore - BossLeft);
    BossKind kind = BossKind::Juggernaut;
    static constexpr bool due(int wave) { return wave >= 10 && wave % 5 == 0; }
    static BossKind at(int wave) { return BossKind(((wave - 10) / 5) % 6); }
    int haste = 0, attacker = BossLeft, rageDelay = 0, slams = 1;
    bool heart = false, followUp = false;
    bool paired() const { return kind == BossKind::Twins && slams == 2; }
    bool callingFlanks() const {
        return active() && kind == BossKind::Mother && tick >= lockOn && tick < strike;
    }
    float width = 36;
    bool charging() const { return kind == BossKind::Juggernaut || kind == BossKind::Twins; }
    bool enraged() const { return kind == BossKind::Twins && parts != 5 && !rageDelay; }
    float strikeX(int i) const {
        if (paired())
            return partX(i ? BossRight : BossLeft);
        return std::clamp(aim, 35.f, 325.f) + (aim < 180 ? 1 : -1) * i * 72;
    }
    int recoverySkip() const;
    float x = 180, y = 186, previousX = 180, previousY = 186, aim = 180, travel = 0;
    int tick = 0, parts = 0, unit = 0;
    bool active() const { return parts != 0; }
    bool warning() const { return tick >= lockOn && tick < strike; }
    float reach() const { return width; }
    float partX(int type) const {
        return x + (type - BossCore) * (kind == BossKind::Twins      ? 88
                                        : kind == BossKind::Behemoth ? 82
                                                                     : 42);
    }
    float partY(int type) const {
        return kind == BossKind::Twins && !paired() && type != attacker ? 186 : y;
    }
};
constexpr float roadSpeed = 52, roadPeriod = 96;
enum Prop { Barrel, Car, Transformer, Barricade, Ammo };
struct RoadObject {
    Prop type = Barrel;
    float x = 0, y = 0, flash = 0;
    int hits = 0;
    bool shootable() const { return hits && type != Barricade; }
    float width() const { return type == Barricade ? 38 : type == Car ? 21 : 13; }
};
constexpr float shieldHalfWidth = 18, shieldHalfHeight = 10, shieldOffset = 9;
struct Zombie {
    float x = 0, y = 0, r, speed, flash;
    int hp, maxHp, type, id;
    float entryX = 0;
    float previousX = x, previousY = y;
    float stun = 0, ability = 0, aim = 0, healed = 0;
    int guard = -1;
    int burnDamage = 0;
    uint8_t burn = 0, chill = 0;
};
struct Puddle {
    float x, y, grace = .35f;
};
enum Evolution { Fire, Electric, Explosive, Cryo, Ricochet, Railgun, Critical, EvolutionCount };
struct Evolutions {
    std::array<Evolution, EvolutionCount> deck{Fire,     Electric, Explosive, Cryo,
                                               Ricochet, Railgun,  Critical};
    int taken = 0, volleys = 0;
    unsigned active = 0;
    bool beam = false;
    Evolution offer(int i) const { return deck[2 * taken + i]; }
    bool has(Evolution e) const { return active & (1u << e); }
    void choose(int i) {
        active |= 1u << offer(i);
        std::swap(deck[taken], deck[2 * taken + i]);
        ++taken;
        volleys = 0;
    }
};
inline constexpr float cardY(int i) {
    return i ? 98 : -39;
}
struct Trace {
    float x, y, endX, endY, life;
    bool beam;
};
enum class Round : uint8_t { Primary, Deflected, Reflected, AmmoBox };
struct Bullet {
    float x, y, vx, vy;
    int damage, hits;
    std::array<int, 7> ids;
    bool critical = false, explosive = false;
    Round kind = Round::Primary;
    bool credited = false;
    bool ricochet() const { return kind == Round::Deflected || kind == Round::Reflected; }
};
struct Spark {
    float x, y, vx, vy, life;
    unsigned color;
};
struct Number {
    float x, y, life;
    int value;
    bool critical = false;
};
struct Weapon {
    static constexpr int maxPermanentShots = 3;
    static constexpr float spreadStep = .05f;
    int upgrades = 0;
    static constexpr int milestones[] = {0, 3, 10, 40};
    int tier() const {
        return int(std::upper_bound(std::begin(milestones), std::end(milestones), upgrades) -
                   milestones);
    }
    static constexpr float maxDamage = 999999, maxRate = 32, maxSpeed = 1150;
    static constexpr int maxPierce = 6;
    float damage = 10;
    int baseDamage() const { return int(damage + .5f); }
    int pellets = 1, pierce = 0;
    float rate = 6, speed = 470;
    int crateHits(bool coins) const;
    void apply(int choice);
    bool available(int choice) const;
};
struct Crate {
    float x = 0, y = 0, delay = 6, boost = 0, flash = 0;
    int hits = 0;
    bool spread = false;
    int required = 3;
};
constexpr float chainWindow = 2.2f, blastRadius = 72;
struct Blast {
    float x, y, life;
    float radius = blastRadius;
    unsigned color = 0xffc457;
};
enum Formation { Cluster, SplitPack, Rush, Swarm };
struct Arrival {
    float x, behind;
    Kind kind;
};
enum Event { Ordinary, Stampede, Blitz, Demolition, SideRush, Armored, Infestation, GoldRush };
inline constexpr const char *eventNames[] = {
    "", "STAMPEDE", "BLITZ", "DEMOLITION", "AMBUSH", "ARMORED DIVISION", "THE SWARM", "GOLD RUSH"};
struct Waves {
    Event event = Ordinary, upcoming = Ordinary, lastEvent = Ordinary;
    Formation shape = Cluster;
    Pool<Arrival, 82> pack{};
    int cursor = 0, packs = 0;
    float speed = 0;
    float spawn = 0, elapsed = 0, travel = 0;
    int level = 1;
};
struct UpgradeLane {
    static constexpr float x = 299, halfWidth = 34;
    std::array<int, 3> items{2, 0, 1};
    int remaining = 0, cost = 0;
    void priceTarget(const Weapon &gun, int wave);
    float flash = 0;
};
struct Ambush {
    float delay = 5, open = 0;
    int side = 0, pending = 0;
    bool both = false;
    bool warns(int door) const { return (both || side == door) && (pending || open > 0); }
};
struct Record {
    int score = 0, wave = 0, coins = 0;
};
struct CoinCrate {
    float x = 0, y = 0, flash = 0, rewardTime = 0;
    int hits = 0, reward = 0, required = 9;
};
inline constexpr const char *difficulties[] = {"EASY", "NORMAL", "HARD"};
struct Finish {
    const char *name;
    int price;
    unsigned base, accent;
};
// Indices are saved as ownership bits. Keep the original four suits in order.
inline constexpr std::array<Finish, 12> suits{{{"ICE", 0, 0x55e6ef, 0x55e6ef},
                                               {"EMBER", 225, 0xff794a, 0xffb673},
                                               {"VIOLET", 450, 0xca94ff, 0xf0ceff},
                                               {"GOLD", 900, 0xffc457, 0xffef99},
                                               {"NAVY", 90, 0x17356a, 0x84baff},
                                               {"MINT", 150, 0x26bb91, 0x91ffdb},
                                               {"ROSE", 330, 0xf45692, 0xffbbd6},
                                               {"ONYX", 660, 0x252632, 0xdedff5},
                                               {"CRIMSON", -1, 0xa81039, 0xff8096},
                                               {"WHITEOUT", -1, 0xffffff, 0x88dcff},
                                               {"ROYAL NAVY", -1, 0x102252, 0xffcf55},
                                               {"APOCALYPSE", -1, 0x454738, 0xc0ff46}}};
inline constexpr std::array<Finish, 11> weapons{{{"STEEL", 0, 0x597687, 0x9dbace},
                                                 {"ADMIRAL", 90, 0x17356a, 0xffd883},
                                                 {"PLASMA", 150, 0x7137bd, 0xef94ff},
                                                 {"FROST", 225, 0x3886c7, 0xa7fbff},
                                                 {"VIPER", 330, 0x176846, 0xb7ff53},
                                                 {"FLARE", 450, 0xa82b21, 0xff8e43},
                                                 {"CHROME", 660, 0x98b5c8, 0xe8ffff},
                                                 {"ECLIPSE", 900, 0x272239, 0xff5798},
                                                 {"OBSIDIAN", -1, 0x221833, 0xbb92ff},
                                                 {"INFERNO", -1, 0xd63114, 0xffd64b},
                                                 {"REACTOR", -1, 0x12695b, 0x83ff46}}};
struct Award {
    const char *goal;
    int target, index;
    bool weapon;
    const Finish &item() const { return weapon ? weapons[index] : suits[index]; }
};
inline constexpr Award awards[] = {
    {"TOTAL KILLS", 10000, 8, false}, {"HARD WAVE", 20, 8, true},
    {"NO DAMAGE WAVE", 10, 9, false}, {"KILL STREAK", 250, 9, true},
    {"BOMBER CHAIN", 15, 10, true},   {"BEST SCORE", 2000000, 10, false},
    {"BOSS TYPES", 6, 11, false}};
struct Stats {
    int64_t ticks = 0, kills = 0, shots = 0, hits = 0, damage = 0, coins = 0, streak = 0, chain = 0,
            cleanWave = 0, bossMask = 0;
    double accuracy() const { return shots ? 100. * hits / shots : 0; }
};
inline constexpr float awardY(int i) {
    return -161 + 54 * i;
}
inline constexpr int medkitHeal[] = {25, 20, 15};
inline constexpr int chestRewards[] = {1, 3, 5};
inline constexpr float shopX(int index) {
    return 103 + 154 * (index % 2);
}
inline constexpr float shopY(int index) {
    return -57 + 57 * (index / 2);
}
struct Game {
    Stats run, total;
    Record prior;
    bool wounded = false;
    int newAwards = 0;
    int district() const { return ((waves.level - 1) / 5) % 6; }
    int64_t progress(int i) const;
    bool earned(const Award &a) const { return (a.weapon ? ownedWeapons : owned) & (1 << a.index); }
    void unlockAwards();
    bool laneMode = false;
    int difficulty = 0, wallet = 0, owned = 1, color = 0, runCoins = 0;
    std::array<Record, 6> records{};
    Record &record() { return records[2 * difficulty + laneMode]; }
    const Record &record() const { return records[2 * difficulty + laneMode]; }
    // Gold Rush can have several unopened chests on the same road.
    std::array<CoinCrate, 4> chests{};
    float chestDelay = 5.5f;
    bool hasChest() const;
    void dropCoins();
    void bank(int amount);
    Pool<Puddle, 12> puddles;
    float goldTime = 0, goldX = 0, goldY = 0;
    void hurt(int loss);
    void moveEnemies();
    int ownedWeapons = 1, weaponSkin = 0;
    bool weaponTab = false;
    int preview = 0;
    std::span<const Finish> catalog() const {
        return {weaponTab ? weapons.data() : suits.data(), 8};
    }
    int equipped() const { return weaponTab ? weaponSkin : color; }
    bool unlocked(int i) const { return (weaponTab ? ownedWeapons : owned) & (1 << i); }
    void equipPreview();
    UpgradeLane lane;
    Ambush ambush;
    float laneY() const { return 210 + (line() - 360) * .38f; }
    float doorY(int side) const {
        return side < 0 ? line() * .42f : laneMode ? laneY() + 60 : line() * .54f;
    }
    void hitLane();
    void refreshLane();
    int rollUpgrade(const Weapon &weapon, int avoid, bool positiveOnly);
    std::array<int, 2> reward{-1, -1};
    void offerReward();
    void claimReward(int i);
    void checkEvolution();
    void grant(int id);
    void flank();
    void spawnZombie(float px, float py, Kind kind, float speed, float entryX = 0);
    Screen screen = Screen::Home, previous = Screen::Home;
    float height = 720, x = 180, target = 180, time = 0, cool = 0, immune = 0, shake = 0;
    float gateY = -100, gateDelay = 2, bonus = 0;
    int left = 0, right = 1, selected = -1, score = 0, hp = 100, serial = 0, cues = 0;
    bool sound = true, effects = true, stats = false;
    int fps = 60;
    int frameFlags() const { return fps == 120 ? 64 : fps == 30 ? 4 : 0; }
    float nextX() const { return x + (target - x) * .42f; }
    uint32_t seed = 1234567, fxSeed = 657;
    Weapon gun;
    Evolutions mods;
    Pool<Trace, 24> traces;
    Crate crate;
    Pool<Blast, 32> rings;
    int streak = 0;
    float streakTime = 0;
    int multiplier() const { return std::min(5, 1 + streak / 5); }
    int shotCount() const { return gun.pellets + (crate.boost > 0 && crate.spread ? 2 : 0); }
    int damage() const { return gun.baseDamage() * (crate.boost > 0 && !crate.spread ? 2 : 1); }
    void supply();
    void kill(Zombie &z);
    Waves waves;
    Boss boss;
    static constexpr int maxArmor = 3;
    int armor = 0;
    float victory = 0;
    void beginBoss();
    void scheduleAttack(bool followUp = false);
    void addBossPart(int type, int hp);
    void updateBoss();
    void resolveBoss(int destroyed);
    void releasePack(float px, float py, int count);
    float roadOffset = 0;
    RoadObject prop;
    int objects = 0;
    void placeObject();
    void scrollRoad();
    int scaledHealth(int base, bool zombie = false) const;
    Pool<Zombie, 512> enemies;
    Pool<Bullet, 768> bullets;
    Pool<Spark, 220> sparks;
    Pool<Number, 40> numbers;
    float line() const { return height - 112; }
    float center() const { return height * .5f; }
    int random(int n);
    void start();
    void tap(float px, float py);
    void drag(float delta);
    void update();
    void advanceWave();
    void fire();
    void collide();
    void gates();
    void burst(float px, float py, int n, unsigned color);
};
inline constexpr const char *labels[] = {"POWER",  "RAPID", "SPLIT",  "RAIL",
                                         "PIERCE", "HEAVY", "FRENZY", "MEDKIT"};
inline constexpr const char *perks[] = {"+1 DMG",    "+0.5 RATE", "+1 SHOT", "+85 SPEED",
                                        "+1 PIERCE", "+3 DMG",    "+1 RATE", "+%d HP"};
inline constexpr const char *costs[] = {"", "",          "-1 DMG", "+0.5 DMG",
                                        "", "-0.5 RATE", "-1 DMG", ""};
} // namespace mile
