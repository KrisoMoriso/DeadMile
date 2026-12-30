#include "renderer.h"
#include <GLES3/gl3.h>
#include <android/log.h>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace mile {
namespace {
using Color = unsigned;
constexpr Color ink = 0x101928, white = 0xfff4da, lime = 0xc4f659, red = 0xff525a, sky = 0x55e6ef,
                gold = 0xffc457, muted = 0x91abb9, panel = 0x24364a;
struct Quad {
    float x, y, w, h;
    uint32_t color;
};
constexpr int capacity = 32768;
Quad batch[capacity];
int count;
float offset;
constexpr float hudBottom = 98;
float scaleY = 1, shiftY = 0;
GLuint program, buffer, vao;
GLint extent;
GLuint shader(GLenum kind, const char *src) {
    auto s = glCreateShader(kind);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char msg[512];
        glGetShaderInfoLog(s, sizeof msg, nullptr, msg);
        __android_log_print(ANDROID_LOG_ERROR, "DeadMile", "%s", msg);
    }
    return s;
}
void rect(float x, float y, float w, float h, Color c, int alpha = 255) {
    if (count < capacity)
        batch[count++] = {x + offset, y * scaleY + shiftY, w, h * scaleY,
                          c | (unsigned(alpha) << 24)};
}
void box(float x, float y, float w, float h, Color c, int a = 255) {
    rect(x - w / 2, y - h / 2, w, h, c, a);
}
// Five columns per glyph, low bit at the top. Merge adjacent lit pixels.
constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+-%.:/";
constexpr unsigned char font[][5] = {
    {126, 9, 9, 9, 126},   {127, 73, 73, 73, 54}, {62, 65, 65, 65, 34},   {127, 65, 65, 34, 28},
    {127, 73, 73, 73, 65}, {127, 9, 9, 9, 1},     {62, 65, 73, 73, 122},  {127, 8, 8, 8, 127},
    {65, 65, 127, 65, 65}, {32, 64, 65, 63, 1},   {127, 8, 20, 34, 65},   {127, 64, 64, 64, 64},
    {127, 2, 12, 2, 127},  {127, 4, 8, 16, 127},  {62, 65, 65, 65, 62},   {127, 9, 9, 9, 6},
    {62, 65, 81, 33, 94},  {127, 9, 25, 41, 70},  {70, 73, 73, 73, 49},   {1, 1, 127, 1, 1},
    {63, 64, 64, 64, 63},  {31, 32, 64, 32, 31},  {127, 32, 24, 32, 127}, {99, 20, 8, 20, 99},
    {3, 4, 120, 4, 3},     {97, 81, 73, 69, 67},  {62, 81, 73, 69, 62},   {0, 66, 127, 64, 0},
    {98, 81, 73, 73, 70},  {34, 65, 73, 73, 54},  {24, 20, 18, 127, 16},  {39, 69, 69, 69, 57},
    {62, 73, 73, 73, 48},  {1, 113, 9, 5, 3},     {54, 73, 73, 73, 54},   {6, 73, 73, 73, 62},
    {8, 8, 62, 8, 8},      {8, 8, 8, 8, 8},       {67, 35, 16, 76, 66},   {0, 96, 96, 0, 0},
    {0, 54, 54, 0, 0},     {32, 16, 8, 4, 2}};
void text(float x, float y, const char *str, float s, Color c, float weight = .16f) {
    x -= (6 * std::strlen(str) - 1) * s * .5f;
    y -= 3.5f * s;
    for (; *str; ++str, x += 6 * s) {
        auto glyph = std::strchr(alphabet, *str);
        if (!glyph)
            continue;
        auto &bits = font[glyph - alphabet];
        for (int j = 0; j < 7; j++) {
            int first = -1;
            for (int i = 0; i <= 5; i++) {
                if (i < 5 && (bits[i] & (1 << j))) {
                    if (first < 0)
                        first = i;
                } else if (first >= 0) {
                    rect(x + s * first, y + s * j, s * (i - first + weight), s * (1 + weight), c);
                    first = -1;
                }
            }
        }
    }
}
template <typename... T>
void label(float x, float y, float s, Color c, const char *fmt, T... args) {
    char buf[64];
    std::snprintf(buf, sizeof buf, fmt, args...);
    text(x, y, buf, s, c);
}
struct District {
    const char *name;
    Color asphalt, edge, stripe, light;
};
constexpr District districts[] = {{"ABANDONED CITY", 0x323d50, 0x394659, 0x566173, 0xff854e},
                                  {"INDUSTRIAL DISTRICT", 0x463539, 0x664334, 0x775044, 0xffad43},
                                  {"BROKEN HIGHWAY", 0x384553, 0x1e2d3e, 0x647384, 0xe4ddbb},
                                  {"MILITARY CHECKPOINT", 0x34433d, 0x51583d, 0x64715a, 0xe5cc73},
                                  {"UNDERGROUND TUNNEL", 0x23233b, 0x413b63, 0x484767, 0x79dafa},
                                  {"NUCLEAR WASTELAND", 0x454032, 0x685639, 0x756242, 0xc3eb59}};
void road(float h, float scroll, int zone = 0) {
    auto &d = districts[zone];
    rect(-6, 0, 372, h, 0x182637);
    rect(19, 0, 322, h, d.edge);
    rect(30, 0, 300, h, d.asphalt);
    for (float y = scroll - roadPeriod; y < h; y += roadPeriod) {
        for (int x : {94, 179, 264})
            rect(x, y, 3, 33, d.stripe);
        for (int x : {9, 346}) {
            rect(x - 2, y, 9, 76, d.edge);
            rect(x, y, 5, 42, d.light);
            rect(x, y + 47, 5, 8, d.light);
        }
        for (int x : {23, 334})
            rect(x, y, 3, 84, 0xebc174);
        for (int side : {-1, 1}) {
            float x = 180 + side * 144;
            switch (zone) {
            case 0:
                box(x - side * 16, y + 43, 17, 2, 0x283449);
                box(x - side * 28, y + 45, 7, 2, 0x283449);
                break;
            case 1:
                box(x, y + 48, 12, 96, 0x743f32);
                box(x - 2, y + 48, 3, 96, 0xab6942);
                for (int j : {16, 66})
                    box(x, y + j, 18, 6, 0xc58557);
                for (int j = 0; j < 4; j++)
                    box(x - side * 18, y + 28 + 6 * j, 16, 3, 0x30292d);
                break;
            case 2:
                box(x + side * 5, y + 42, 5, 80, muted);
                for (int j = 0; j < 6; j++)
                    box(x - side * (4 + j * 6), y + 18 + j * 4 + (j % 2) * 4, 8, 5, 0x232e3c);
                box(x - side * 12, y + 62, 15, 9, d.stripe);
                break;
            case 3:
                for (int j = 0; j < 6; j++)
                    box(x, y + 8 + 14 * j, 13, 12, j % 2 ? ink : d.light);
                for (int j = 0; j < 5; j++)
                    box(x - side * 17, y + 14 + j * 6, 18, 5, 0x626847);
                box(x - side * 17, y + 30, 3, 25, 0x464d37);
                break;
            case 4:
                box(x + side * 11, y + 44, 46, 16, 0x323154);
                box(x, y + 44, 38, 5, d.light);
                box(x, y + 44, 28, 2, white);
                box(x - side * 34, y + 44, 20, 2, d.stripe);
                break;
            case 5:
                box(x, y + 45, 15, 53, d.edge);
                for (int j = 0; j < 4; j++)
                    box(x - side * (7 + j * 6), y + 24 + (j % 3) * 9, 9, 7, d.stripe);
                box(x - side * 14, y + 64, 15, 14, ink);
                box(x - side * 14, y + 64, 11, 10, d.light);
                box(x - side * 14, y + 64, 4, 4, ink);
                break;
            }
        }
    }
}
void zombie(float x, float y, int type, float s, bool hit, float stride) {
    Color skin = hit ? white : type == 1 ? 0xff8a59 : type == 2 ? 0xb59af4 : 0x9ed75e;
    Color coat = hit ? white : type == 2 ? 0x704c91 : type == 1 ? 0xa63748 : 0x417e65;
    if (type == Bomber && !hit) {
        skin = 0xff4056;
        coat = 0x9c1838;
    }
    if (!hit) {
        switch (type) {
        case Splitter:
            skin = 0xef94ff;
            coat = 0xa23d93;
            break;
        case Shield:
            skin = 0x94bbda;
            coat = 0x375273;
            break;
        case Medic:
            skin = 0x70e2ae;
            coat = white;
            break;
        case Leaper:
            skin = sky;
            coat = 0x217ea1;
            break;
        case Volatile:
            skin = 0xddff37;
            coat = 0x629914;
            break;
        case Golden:
            skin = gold;
            coat = 0xc68121;
            break;
        default:
            break;
        }
    }
    auto part = [&](float a, float b, float w, float h, Color c) {
        box(x + a * s, y + b * s, w * s, h * s, c);
    };
    part(0, 8, 21, 9, 0x20283a);
    for (int k : {-1, 1})
        part(k * 4, 9 + k * stride, 5, 7, ink);
    part(0, 3, 20, 13, ink);
    part(0, 3, 17, 10, coat);
    for (int k : {-1, 1})
        part(k * 9, 7 - k * stride, 4, 7, skin);
    part(0, -4, 16, 15, ink);
    part(0, -5, 13, 12, skin);
    part(-1, -10, 10, 2, hit ? white : 0xd9ed99);
    part(0, -3, 13, 4, ink);
    for (int k : {-1, 1})
        part(k * 3.5f, -3, 3, 2, type == 2 ? red : gold);
    part(0, 1, 5, 2, ink);
    if (type == 2) {
        part(0, -10, 17, 4, gold);
        part(-3, -10, 3, 4, ink);
    }
    if (type == Bomber) {
        part(0, 6, 12, 8, ink);
        part(0, 6, 8, 6, red);
        part(0, 6, 3, 4, white);
        part(0, -12, 4, 4, gold);
    }
    if (type == Splitter) {
        for (int k : {-1, 1}) {
            part(k * 7, -10, 7, 7, ink);
            part(k * 7, -10, 4, 4, skin);
        }
        part(0, 6, 2, 7, ink);
    } else if (type == Shield) {
        part(0, -11, 19, 5, ink);
        part(0, -12, 16, 3, sky);
    } else if (type == Medic) {
        part(0, -10, 17, 8, white);
        part(0, -10, 7, 3, red);
        part(0, -10, 3, 7, red);
    } else if (type == Leaper) {
        for (int k : {-1, 1}) {
            part(k * 9, 10, 6, 8, sky);
            part(k * 9, 6, 6, 3, ink);
        }
    } else if (type == Volatile) {
        part(0, 5, 8, 7, ink);
        part(0, 5, 4, 4, lime);
        for (int k : {-1, 1})
            part(k * 8, -7, 4, 5, lime);
    } else if (type == Golden) {
        part(0, -11, 19, 4, gold);
        for (int i : {-7, 0, 7})
            part(i, -14, 4, 5, gold);
        part(0, 6, 6, 6, white);
    }
    if (type == 1)
        part(0, 4, 10, 2, gold);
}
void shieldPlate(const Zombie &z) {
    float x = z.x, y = z.y + shieldOffset;
    Color rim = z.flash > 0 ? white : sky;
    // Stepped lower edge, steel corners and a central white chevron.
    box(x, y, 2 * shieldHalfWidth, 2 * shieldHalfHeight, ink);
    box(x, y + 10, 24, 5, ink);
    box(x, y + 13, 12, 4, ink);
    box(x, y, 32, 16, rim);
    box(x, y + 9, 20, 3, rim);
    box(x, y + 11, 10, 3, rim);
    box(x, y, 26, 12, 0x174479);
    box(x, y + 7, 16, 3, 0x174479);
    for (int k : {-1, 1}) {
        box(x + k * 14, y, 2, 10, white);
        box(x + k * 6, y - 2, 5, 4, white);
        box(x + k * 3, y + 1, 4, 4, white);
    }
    box(x, y + 4, 4, 4, white);
    if (z.hp < z.maxHp) {
        box(x, z.y - 21, 32, 5, ink);
        rect(x - 15, z.y - 22.5f, 30.f * z.hp / z.maxHp, 3, sky);
    }
}
void hero(float x, float y, float pulse, int tier, int color, int skin) {
    const auto &suit = suits[color];
    const auto &gun = weapons[skin];
    box(x, y + 12, 32, 10, ink);
    for (int k : {-1, 1}) {
        box(x + k * 7, y + 11, 8, 10, 0x101928);
        box(x + k * 11, y, 9, 13, suit.base);
        if (color)
            box(x + k * 11, y - 3, 8, 2, suit.accent);
    }
    box(x, y, 23, 22, ink);
    box(x, y + 6, 21, 6, 0x247897);
    box(x, y + 5, 9, 3, gold);
    Color trim = skin ? gun.accent : tier == 4 ? red : tier == 3 ? gold : sky;
    if (tier > 1) {
        box(x, y - 15, 10 + tier * 5, 10, ink);
        box(x, y - 16, 8 + tier * 5, 4, trim);
    }
    for (int i = 0; i < tier; i++) {
        float bx = x + (i - (tier - 1) * .5f) * 8;
        float tip = y - 24 - tier * 2 + std::abs(bx - x) * .35f;
        box(bx, (tip + y - 10) * .5f, 8, y - 10 - tip, ink);
        box(bx, tip + 6, skin ? 6 : 4, skin ? 14 : 10, gun.base);
        if (skin) {
            box(bx - 2, tip + 6, 1, 7, gun.accent);
            box(bx, tip + 10, 6, 2, trim);
            if (skin == 1)
                box(bx, tip + 6, 6, 2, white);
        }
        box(bx, tip, 6, 4, trim);
        if (pulse > 0) {
            box(bx, tip - 5, 10, 4, gold);
            box(bx, tip - 5, 4, 11, white);
        }
    }
    box(x, y - 5, 20, 17, color ? suit.base : white);
    box(x, y - 7, 20, 7, 0x17425c);
    box(x - 3, y - 8, 11, 3, suit.accent);
    if (color >= 4)
        box(x, y - 13, 16, 2, suit.accent);
    if (color == 10) {
        box(x, y - 16, 16, 3, gold);
        for (int k : {-1, 0, 1})
            box(x + k * 7, y - 18, 3, 5, gold);
        box(x, y + 5, 18, 3, gold);
    }
    box(x, y + 1, 4, 4, 0xff8741);
}
void perkText(const Game &g, int id, float x, float y, float size, Color color) {
    if (id == 7)
        label(x, y, size, color, perks[id], medkitHeal[g.difficulty]);
    else
        text(x, y, perks[id], size, color);
}
void gate(const Game &g, float x, float y, int id, Color c, bool hot) {
    box(x, y, 152, 57, ink, 175);
    for (int k : {-1, 1})
        box(x + k * 75, y, 3, 59, c);
    box(x, y + 28, 152, hot ? 5 : 2, c);
    box(x, y - 20, 152, 17, c);
    text(x, y - 20, labels[id], 1.65f, ink);
    perkText(g, id, x, y + 2, 1.92f, white);
    text(x, y + 17, costs[id], 1.32f, id == 3 ? lime : 0xff9b8a);
    if (hot)
        for (int i = 0; i < 3; i++)
            box(x, y + 33 + i * 2, 11 - i * 4, 2, c);
}
void button(float y, const char *title, bool main = false) {
    box(180, y + 4, 252, 46, 0x060f1b);
    box(180, y, 252, 46, main ? lime : panel);
    rect(54, y - 23, 252, 2, main ? 0xe8ff91 : 0x40556a);
    text(180, y, title, 2.25f, main ? ink : white);
}
void records(const Game &g, float y) {
    label(103, y, 1.55f, gold, "BEST %06d", g.record().score);
    if (g.record().wave)
        label(254, y, 1.55f, sky, "BEST WAVE %d", g.record().wave);
    else
        text(254, y, "BEST WAVE -", 1.55f, sky);
}
void coin(float x, float y) {
    box(x, y, 14, 10, 0xc67321);
    box(x, y, 10, 14, gold);
    box(x, y - 1, 12, 9, gold);
    box(x, y, 3, 8, 0xa55b20);
    box(x - 3, y - 4, 3, 2, white);
}
struct Card {
    const char *name, *line1, *line2;
    Color color;
    uint8_t icon[9];
};
constexpr Card cards[EvolutionCount] = {
    {"INCENDIARY",
     "BURN FOR 1 SECOND",
     "4 TICKS OF 25% DAMAGE",
     0xff904d,
     {8, 12, 14, 46, 127, 119, 99, 54, 28}},
    {"ELECTRIC",
     "25% CHANCE TO ARC",
     "2 JUMPS AT HALF DAMAGE",
     0xffe525,
     {6, 12, 24, 62, 127, 12, 24, 48, 32}},
    {"EXPLOSIVE",
     "EVERY 10TH VOLLEY",
     "ONE ROUND BLASTS THE PACK",
     gold,
     {8, 73, 42, 28, 119, 28, 42, 73, 8}},
    {"CRYO", "SLOW MOVEMENT BY 45%", "LASTS 1.5 SECONDS", sky, {8, 42, 73, 42, 28, 42, 73, 42, 8}},
    {"RICOCHET",
     "SPENT ROUNDS BOUNCE",
     "ONE MORE HIT AT HALF DMG",
     lime,
     {71, 67, 69, 72, 80, 96, 80, 72, 68}},
    {"RAILGUN",
     "BEAM EVERY 18 VOLLEYS",
     "3X DAMAGE UNTIL A SHIELD",
     0x6daaff,
     {8, 28, 8, 42, 42, 42, 8, 28, 62}},
    {"CRITICAL", "1 IN 8 ROUNDS", "TRIPLE DAMAGE", red, {28, 34, 73, 8, 107, 8, 73, 34, 28}}};
void emblem(float x, float y, const Card &card, float s) {
    for (int row = 0; row < 9; ++row)
        for (int col = 0; col < 7; ++col)
            if (card.icon[row] & (64 >> col))
                box(x + (col - 3) * s, y + (row - 4) * s, s + .1f, s + .1f, card.color);
}
void evolutionMenu(const Game &g) {
    const float m = g.center();
    road(g.height, g.roadOffset, g.district());
    rect(0, 0, 360, g.height, ink, 205);
    label(180, m - 191, 1.8f, gold, "MK %d   /   WAVE %d", g.gun.tier(), g.waves.level);
    if (g.reward[0] >= 0) {
        text(180, m - 154, "BOSS REWARD", 3.42f, white, .28f);
        text(180, m - 122, g.reward[1] < 0 ? "TAP TO CLAIM" : "PICK ONE FOR THIS RUN", 1.48f,
             muted);
        for (int i = 0; i < 2; ++i) {
            int id = g.reward[i];
            if (id < 0)
                continue;
            float y = m + cardY(i);
            Color trim = i ? gold : sky;
            box(180, y + 4, 304, 120, ink);
            box(180, y, 304, 120, panel);
            box(31, y, 6, 120, trim);
            text(180, y - 25, labels[id], 2.7f, trim);
            text(180, y + 8, perks[id], 2.2f, white);
            text(180, y + 32, costs[id], 1.6f, lime);
        }
        label(180, m + 191, 1.55f, gold, "+%d COINS   /   ARMOR %d/3",
              3 * chestRewards[g.difficulty], g.armor);
        return;
    }
    text(180, m - 154, "EVOLVE WEAPON", 3.42f, white, .28f);
    text(180, m - 122, "PICK ONE FOR THIS RUN", 1.48f, muted);
    for (int i = 0; i < 2; ++i) {
        const auto &c = cards[g.mods.offer(i)];
        float y = m + cardY(i);
        box(180, y + 4, 304, 120, ink);
        box(180, y, 304, 120, panel);
        box(31, y, 6, 120, c.color);
        box(72, y, 54, 76, ink);
        emblem(72, y, c, 5);
        text(211, y - 29, c.name, 2.52f, c.color, .25f);
        text(211, y + 1, c.line1, 1.42f, white);
        text(211, y + 21, c.line2, 1.42f, white);
    }
    if (g.mods.taken) {
        auto &c = cards[g.mods.deck[0]];
        label(180, m + 191, 1.55f, c.color, "EQUIPPED  /  %s", c.name);
    } else
        label(180, m + 191, 1.48f, muted, "NEXT CHOICE AT %d UPGRADES", Weapon::milestones[3]);
}
void statsGrid(const Stats &s, float top) {
    for (int i = 0; i < 8; i++) {
        float x = 102 + 156 * (i % 2), y = top + 48 * (i / 2);
        box(x, y, 150, 44, panel);
        constexpr const char *titles[] = {"TIME",   "KILLS",       "SHOTS", "ACCURACY",
                                          "DAMAGE", "BEST STREAK", "COINS", "BOMBER CHAIN"};
        text(x, y - 10, titles[i], 1.28f, muted);
        auto value = [&](int64_t n) {
            label(x, y + 8,
                  n >= 1000000000000LL ? 1.26f
                  : n >= 1000000000    ? 1.7f
                                       : 2.1f,
                  white, "%lld", (long long)n);
        };
        auto sec = s.ticks / 60;
        switch (i) {
        case 0:
            label(x, y + 8, 1.96f, white, "%lld:%02d:%02d", (long long)(sec / 3600),
                  int(sec / 60 % 60), int(sec % 60));
            break;
        case 1:
            value(s.kills);
            break;
        case 2:
            value(s.shots);
            break;
        case 3:
            label(x, y + 8, 2.1f, white, "%.1f%%", s.accuracy());
            break;
        case 4:
            value(s.damage);
            break;
        case 5:
            value(s.streak);
            break;
        case 6:
            value(s.coins);
            break;
        case 7:
            value(s.chain);
            break;
        }
    }
}
void awardsMenu(const Game &g, float m) {
    text(180, m - 244, "ACHIEVEMENTS", 3.1f, gold);
    text(180, m - 211, "TAP AN EARNED REWARD TO EQUIP", 1.43f, white);
    for (int i = 0; i < int(std::size(awards)); ++i) {
        auto &a = awards[i];
        auto &f = a.item();
        float y = m + awardY(i);
        bool done = g.earned(a), equipped = (a.weapon ? g.weaponSkin : g.color) == a.index;
        box(180, y, 310, 49, equipped ? 0x284738 : panel);
        if (a.weapon) {
            for (int k : {-1, 1}) {
                box(51 + 5 * k, y, 8, 28, f.base);
                box(51 + 5 * k, y - 10, 7, 5, f.accent);
                box(51 + 5 * k, y + 6, 7, 3, f.accent);
            }
        } else
            hero(51, y + 5, 0, 1, a.index, g.weaponSkin);
        text(126, y - 8, f.name, 1.62f, f.accent);
        text(126, y + 9, a.weapon ? "WEAPON" : "SUIT", 1.12f, muted);
        text(256, y - 9, a.goal, 1.32f, white);
        if (done)
            text(256, y + 9, equipped ? "EQUIPPED" : "EQUIP", 1.39f, lime);
        else
            label(256, y + 9, 1.26f, gold, "%d / %d", int(g.progress(i)), a.target);
        rect(25, y + 22, 310 * std::min(1.f, float(g.progress(i)) / a.target), 2, f.accent);
    }
    button(m + 235, "BACK");
}
void results(const Game &g, float m) {
    label(180, m - 244, 1.55f, red, "OVERRUN  /  %s  /  %s", g.laneMode ? "LANE" : "CLASSIC",
          difficulties[g.difficulty]);
    label(180, m - 211, 3.55f, white, "%06d", g.score);
    bool score = g.score > g.prior.score, wave = g.waves.level > g.prior.wave,
         coins = g.runCoins > g.prior.coins;
    label(180, m - 184, 1.5f, gold, "WAVE %d   /   BEST %d", g.waves.level, g.record().score);
    if (score || wave || coins)
        label(180, m - 164, 1.3f, lime, "NEW BEST  %s%s%s", score ? " SCORE" : "",
              wave ? " WAVE" : "", coins ? " COINS" : "");
    statsGrid(g.run, m - 128);
    label(180, m + 58, 1.42f, sky, "MK%d  %d DMG  %.1f/S  %d SHOTS", g.gun.tier(),
          g.gun.baseDamage(), g.gun.rate, g.gun.pellets);
    label(180, m + 78, 1.32f, muted, "SPEED %.0f   PIERCE %d", g.gun.speed, g.gun.pierce);
    for (int i = 0; i < g.mods.taken; i++) {
        auto &c = cards[g.mods.deck[i]];
        text(g.mods.taken == 1 ? 180 : 106 + 148 * i, m + 100, c.name, 1.63f, c.color);
    }
    if (g.newAwards) {
        int first = 0;
        while (!(g.newAwards & (1 << first)))
            ++first;
        label(180, m + 125, 1.44f, lime, "UNLOCKED  %s%s", awards[first].item().name,
              (g.newAwards & (g.newAwards - 1)) ? " AND MORE" : "");
    }
    button(m + 163, "RETRY", true);
    for (int i = 0; i < 2; ++i) {
        box(115 + i * 130, m + 222, 122, 46, panel);
        text(115 + i * 130, m + 222, i ? "MAIN MENU" : "SETTINGS", 1.65f, white);
    }
}
void menu(Game &g) {
    float m = g.center();
    if (g.screen == Screen::Lost) {
        results(g, m);
        return;
    }
    if (g.screen == Screen::Awards) {
        awardsMenu(g, m);
        return;
    }
    if (g.screen == Screen::Lifetime) {
        text(180, m - 225, "LIFETIME", 4, sky);
        text(180, m - 187, "ALL MODES AND DIFFICULTIES", 1.42f, muted);
        statsGrid(g.total, m - 135);
        label(180, m + 71, 1.65f, gold, "BEST WAVE %d   /   SCORE %d",
              std::max_element(g.records.begin(), g.records.end(),
                               [](auto &a, auto &b) { return a.wave < b.wave; })
                  ->wave,
              int(g.progress(5)));
        int n = 0;
        for (auto &a : awards)
            n += g.earned(a);
        label(180, m + 120, 1.7f, lime, "%d / 7 REWARDS UNLOCKED", n);
        button(m + 178, "ACHIEVEMENTS", true);
        button(m + 235, "BACK");
        return;
    }
    if (g.screen == Screen::Evolve) {
        evolutionMenu(g);
        return;
    }
    if (g.screen == Screen::Shop) {
        const auto &item = g.catalog()[g.preview];
        text(99, m - 239, "LOCKER", 3, white);
        coin(240, m - 239);
        label(288, m - 239, 1.8f, gold, "%d", g.wallet);
        box(180, m - 181, 300, 78, 0x182b42);
        // Enlarge the actual hero geometry for a preview of the selected combination.
        int first = count;
        hero(86, m - 171, 0, 3, g.weaponTab ? g.color : g.preview,
             g.weaponTab ? g.preview : g.weaponSkin);
        for (int i = first; i < count; ++i) {
            auto &q = batch[i];
            q.x = 86 + (q.x - 86) * 1.5f;
            q.y = m - 171 + (q.y - m + 171) * 1.5f;
            q.w *= 1.5f;
            q.h *= 1.5f;
        }
        text(222, m - 193, item.name, 2.52f, item.accent);
        text(222, m - 167, g.weaponTab ? "WEAPON SKIN" : "SUIT COLOR", 1.4f, muted);
        for (int i = 0; i < 2; ++i) {
            bool hot = i == int(g.weaponTab);
            box(shopX(i), m - 113, 146, 38, hot ? sky : panel);
            text(shopX(i), m - 113, i ? "WEAPONS" : "SUITS", 1.9f, hot ? ink : white);
        }
        for (int i = 0; i < int(g.catalog().size()); ++i) {
            const auto &f = g.catalog()[i];
            float x = shopX(i), y = m + shopY(i);
            if (i == g.preview)
                box(x, y, 148, 52, f.accent);
            box(x, y, 144, 48, panel);
            if (g.weaponTab) {
                for (int k : {-1, 1}) {
                    box(x - 48 + k * 6, y, 10, 30, ink);
                    box(x - 48 + k * 6, y, 7, 26, f.base);
                    box(x - 48 + k * 6, y - 11, 7, 5, f.accent);
                    box(x - 48 + k * 6, y + 4, 7, 3, f.accent);
                }
                box(x - 48, y + 11, 26, 5, f.accent);
            } else
                hero(x - 48, y + 6, 0, 1, i, g.weaponSkin);
            text(x + 17, y - 9, f.name, 1.64f, white);
            if (g.unlocked(i))
                text(x + 17, y + 10, i == g.equipped() ? "EQUIPPED" : "OWNED", 1.24f,
                     i == g.equipped() ? lime : muted);
            else {
                coin(x - 1, y + 10);
                label(x + 30, y + 10, 1.5f, gold, "%d", f.price);
            }
        }
        if (g.preview == g.equipped())
            button(m + 177, "EQUIPPED");
        else if (g.unlocked(g.preview))
            button(m + 177, "EQUIP", true);
        else {
            bool afford = g.wallet >= item.price;
            box(180, m + 177, 252, 46, afford ? lime : panel);
            if (afford)
                label(180, m + 177, 1.78f, ink, "BUY + EQUIP  %d", item.price);
            else
                label(180, m + 177, 1.76f, muted, "NEED %d MORE", item.price - g.wallet);
        }
        button(m + 234, "BACK");
        return;
    }
    if (g.screen == Screen::Settings) {
        text(180, m - 149, "SETTINGS", 4, sky);
        button(m - 65, g.sound ? "SOUND    ON" : "SOUND    OFF");
        button(m - 6, g.effects ? "EFFECTS  ON" : "EFFECTS  OFF");
        button(m + 53, g.fps == 120  ? "120 FPS  HIGH"
                       : g.fps == 30 ? "30 FPS  ECO"
                                     : "60 FPS  FULL");
        button(m + 136, "BACK", true);
        return;
    }
    if (g.screen == Screen::Home) {
        // Banded sunset, skyline, and the last stretch of highway.
        for (int j = -22; j <= 22; j++) {
            float r = std::sqrt(484.f - j * j) * 4;
            box(180, m - 148 + j * 4, 2 * r, j < 0 ? 4 : 3, j < 0 ? gold : 0xff7753);
        }
        for (int i = 0; i < 18; i++) {
            int h = 22 + (i * 47) % 63;
            rect(i * 20, m - 75 - h, 21, h, 0x203449);
            rect(i * 20 + 5, m - 84 - h, 3, 13, 0x203449);
            for (int j = 12; j < h; j += 11)
                rect(i * 20 + 5, m - 75 - j, 5, 3, 0x537083);
        }
        rect(0, m - 77, 360, 90, ink);
        for (int i = -3; i <= 3; i++)
            zombie(180 + i * 48, m - 116 + std::abs(i) * 10, (i + 3) % 3, 2.9f - std::abs(i) * .45f,
                   false, 1);
        box(180, m - 49, 339, 72, ink);
        text(180, m - 47, "DEAD MILE", 5.9f, 0x572a40, .36f);
        text(180, m - 52, "DEAD MILE", 5.9f, lime, .36f);
        for (int i = 0; i < 2; ++i) {
            const auto &r = g.records[g.difficulty * 2 + i];
            label(180, m + 1 + i * 17, 1.27f, i ? sky : gold, "%s  BEST %06d  WAVE %d  COINS %d",
                  i ? "LANE   " : "CLASSIC", r.score, r.wave, r.coins);
        }
        for (int i = 0; i < 3; i++) {
            float x = 96 + i * 84;
            bool selected = i == g.difficulty;
            Color c = i == 0 ? lime : i == 1 ? sky : 0xff8566;
            box(x, m + 55, 80, 34, selected ? c : panel);
            text(x, m + 55, difficulties[i], 1.68f, selected ? ink : c);
        }
        button(m + 112, "CLASSIC GATES", true);
        button(m + 169, "UPGRADE LANE");
        for (int i = 0; i < 3; i++)
            box(96 + i * 84, m + 226, 80, 46, panel);
        text(96, m + 217, "LOCKER", 1.46f, suits[g.color].accent);
        coin(72, m + 235);
        label(105, m + 235, 1.25f, gold, "%d", g.wallet);
        text(180, m + 226, "STATS", 1.7f, sky);
        text(264, m + 226, "SETTINGS", 1.4f, white);
        return;
    } else {
        text(180, m - 178, g.laneMode ? "UPGRADE LANE" : "CLASSIC GATES", 1.7f,
             g.laneMode ? sky : gold);
        text(180, m - 135, "PAUSED", 5, sky);
        label(180, m - 68, 3, white, "%06d", g.score);
        label(180, m - 32, 1.8f, white, "WAVE %d   /   ARMOR %d/3", g.waves.level, g.armor);
        records(g, m + 5);
        label(180, m + 27, 1.45f, gold, "%s  COINS %d  BEST %d", difficulties[g.difficulty],
              g.runCoins, g.record().coins);
        button(m + 65, "RESUME", true);
        button(m + 183, "MAIN MENU");
        for (int i = 0; i < g.mods.taken; ++i) {
            auto &c = cards[g.mods.deck[i]];
            text(g.mods.taken == 1 ? 180 : 111 + i * 138, m + 228, c.name, 1.65f, c.color);
        }
    }
    button(m + 124, "SETTINGS");
}
void drawCrate(const Crate &c) {
    Color trim = c.spread ? sky : gold;
    box(c.x, c.y, 36, 36, ink);
    box(c.x, c.y, 32, 32, c.flash > 0 ? white : trim);
    box(c.x, c.y, 26, 23, ink);
    text(c.x, c.y - 1, c.spread ? "+2" : "X2", 1.9f, trim);
    for (int i = -1; i <= 1; i++)
        box(c.x + i * 10, c.y + 14, 8, 4, (i + 1) * c.required < 3 * c.hits ? white : ink);
}
void drawChest(const CoinCrate &c, float y) {
    box(c.x, y, 42, 40, ink);
    box(c.x, y - 3, 38, 30, c.flash > 0 ? white : 0xb86a2f);
    box(c.x, y - 4, 38, 4, ink);
    for (int k : {-1, 1})
        box(c.x + 13 * k, y - 3, 4, 30, gold);
    box(c.x, y - 4, 18, 18, ink);
    coin(c.x, y - 4);
    for (int i = 0; i < 6; i++)
        box(c.x - 15 + 6 * i, y + 16, 4, 4, i * c.required < 6 * c.hits ? gold : panel);
    box(c.x, y - 28, 42, 14, ink);
    label(c.x, y - 28, 1.38f, gold, "+%d", c.reward);
}
void shockwave(const Blast &b) {
    constexpr float dirs[][2] = {{1, 0}, {.924f, .383f}, {.707f, .707f}, {.383f, .924f}, {0, 1}};
    float t = b.life / .24f, r = b.radius * (1 - t * t);
    for (int sx : {-1, 1})
        for (int sy : {-1, 1})
            for (auto &d : dirs)
                box(b.x + sx * d[0] * r, b.y + sy * d[1] * r, 9 * t + 2, 9 * t + 2,
                    t > .65f ? white : b.color);
    if (t > .68f) {
        box(b.x, b.y, 70, 7, red);
        box(b.x, b.y, 8, 60, gold);
        box(b.x, b.y, 21, 21, white);
    }
}
void drawLane(const Game &g) {
    auto &l = g.lane;
    if (l.items[0] < 0)
        return;
    float x = l.x, y = g.laneY();
    rect(x - 34, 68, 68, g.line() - 68, 0x163948, 160);
    for (int k : {-1, 1})
        rect(x + 34 * k, 68, 2, g.line() - 68, sky, 140);
    for (int i = 2; i >= 0; --i) {
        if (l.items[i] < 0)
            continue;
        float cy = y - i * 50;
        Color trim = i ? muted : l.flash > 0 ? white : gold;
        box(x, cy, 68, 46, trim);
        box(x, cy + 1, 64, 41, ink);
        text(x, cy - 11, labels[l.items[i]], 1.38f, trim);
        text(x, cy + 1, perks[l.items[i]], 1.05f, white);
        if (i)
            text(x, cy + 12,
                 *costs[l.items[i]] ? costs[l.items[i]]
                 : i == 1           ? "NEXT"
                                    : "THEN",
                 1.05f, muted);
        else {
            label(x, cy + 12, 1.24f, gold, "%d HITS", l.remaining);
            rect(x - 32, cy + 18, 64.f * (1 - float(l.remaining) / l.cost), 4, sky);
        }
    }
    for (int i = 0; i < 3; i++)
        box(x, y + 30 + i * 3, 5 + i * 6, 2, gold);
    if (*costs[l.items[0]])
        text(x, y + 47, costs[l.items[0]], 1.15f, white);
}
void buildings(const Game &g) {
    const auto &a = g.ambush;
    for (int side : {-1, 1}) {
        bool open = a.warns(side) || g.boss.callingFlanks();
        float y = g.doorY(side);
        float x = 180 + side * 169;
        box(x, y, 29, 100, ink);
        box(x, y, 24, 94, 0x556279);
        for (int k : {-1, 1}) {
            box(x, y + k * 33, 18, 16, 0x22334b);
            box(x - 4, y + k * 33, 5, 10, gold);
            box(x + 4, y + k * 33, 5, 10, 0x7592a0);
            box(x, y + k * 18, 26, 4, open ? red : muted);
        }
        box(x, y, 26, 31, ink);
        if (open) {
            box(x, y, 20, 24, 0x542131);
            box(x, y - 3, 4, 10, gold);
            box(x, y + 6, 4, 4, gold);
        } else
            for (int j = -2; j <= 2; j++)
                box(x, y + j * 5, 21, 3, 0x40516a);
    }
}
void weaponPanel(const Game &g) {
    const auto &gun = g.gun;
    const int upgrade = g.bonus > 0 ? g.selected : -1;
    auto tile = [&](float x, float width, const char *title, bool highlight) {
        box(x, 74, width, 38, highlight ? 0x375142 : panel);
        text(x, 64, title, std::strlen(title) > 6 ? .96f : 1.32f, highlight ? lime : 0xb5c9db);
        return highlight ? lime : white;
    };
    box(25, 74, 38, 38, panel);
    label(25, 65, 1.6f, gold, "MK%d", gun.tier());
    if (gun.tier() < 4)
        label(25, 82, 1.18f, white, "%d/%d", gun.upgrades, Weapon::milestones[gun.tier()]);
    else
        text(25, 82, "MAX", 1.35f, lime);

    Color dmg = tile(84, 74, gun.damage >= Weapon::maxDamage ? "DMG MAX" : "DMG",
                     upgrade == 0 || upgrade == 5 || upgrade == 3);
    float size = g.damage() >= 1000000 ? 1.65f : g.damage() >= 100000 ? 1.9f : 2.1f;
    label(84, 81, size, g.damage() > gun.baseDamage() ? gold : dmg, "%d", g.damage());
    Color rate = tile(151, 54, gun.rate >= Weapon::maxRate ? "RATE MAX" : "RATE/S",
                      upgrade == 1 || upgrade == 6);
    label(151, 81, 2.1f, rate, "%.1f", gun.rate);

    tile(209, 56, gun.pellets == Weapon::maxPermanentShots ? "SHOTS MAX" : "SHOTS", upgrade == 2);
    const int shots = g.shotCount();
    const int slots = std::max(Weapon::maxPermanentShots, shots);
    const float pitch = 48.f / slots;
    for (int i = 0; i < slots; ++i) {
        float x = 185 + (i + .5f) * pitch;
        bool active = i < shots;
        Color c = i < gun.pellets ? lime : sky;
        box(x, 81, pitch - 3, 16, active ? c : 0x455b70);
        if (!active)
            box(x, 81, pitch - 7, 12, ink);
    }

    Color speed =
        tile(267, 54, gun.speed >= Weapon::maxSpeed ? "SPEED MAX" : "SPEED", upgrade == 3);
    label(267, 81, 2.1f, speed, "%.0f", gun.speed);
    Color pierce =
        tile(326, 58, gun.pierce == Weapon::maxPierce ? "PIERCE MAX" : "PIERCE", upgrade == 4);
    label(326, 81, 2.1f, pierce, "%d", gun.pierce);
}
void roadObject(const RoadObject &p, float dt) {
    float x = p.x, y = p.y - roadSpeed * dt, w = p.width();
    Color body = p.flash > 0             ? white
                 : p.type == Barrel      ? 0xe33629
                 : p.type == Car         ? 0xac4932
                 : p.type == Transformer ? 0x268ab4
                 : p.type == Ammo        ? 0x54762e
                                         : 0x98603f;
    box(x, y + 3, w * 2 + 4, 30, ink);
    box(x, y, w * 2, 26, body);
    switch (p.type) {
    case Barrel:
        for (int k : {-1, 1})
            box(x, y + k * 9, 28, 3, ink);
        box(x, y + 2, 10, 8, gold);
        box(x + 2, y - 3, 4, 5, gold);
        box(x, y + 4, 4, 4, white);
        break;
    case Car:
        box(x, y - 3, 34, 13, ink);
        box(x, y - 4, 30, 7, muted);
        box(x - 6, y - 4, 3, 9, ink);
        for (int k : {-1, 1}) {
            box(x + k * 14, y + 9, 8, 4, gold);
            box(x + k * 16, y + 14, 6, 4, ink);
        }
        break;
    case Transformer:
        for (int k : {-1, 1})
            box(x + k * 8, y - 14, 4, 7, white);
        box(x + 2, y - 5, 5, 8, white);
        box(x, y, 11, 4, white);
        box(x - 2, y + 5, 5, 8, white);
        break;
    case Barricade:
        for (int k : {-1, 1})
            box(x + k * 27, y, 7, 32, ink);
        box(x, y, 2 * w, 12, gold);
        for (int i = -3; i <= 3; i++) {
            box(x + i * 10, y + 3, 5, 6, ink);
            box(x + i * 10 + 3, y - 3, 5, 6, ink);
        }
        break;
    case Ammo:
        for (int i : {-6, 0, 6}) {
            box(x + i, y, 4, 13, gold);
            box(x + i, y - 7, 2, 3, white);
        }
        break;
    }
    if (p.hits > 1)
        for (int i = 0; i < p.hits; i++)
            box(x + (i - (p.hits - 1) * .5f) * 6, y - 17, 4, 3, white);
}
void drawBoss(const Game &g, float back) {
    auto &b = g.boss;
    float x = b.x + (b.previousX - b.x) * back, y = b.y + (b.previousY - b.y) * back;
    bool jug = b.kind == BossKind::Juggernaut;
    bool acid = b.kind == BossKind::Spitter, giant = b.kind == BossKind::Behemoth;
    if (!b.charging() && !acid && !giant && b.tick >= Boss::strike && b.tick < Boss::strike + 8) {
        Color c = b.kind == BossKind::Mother ? lime : gold;
        rect(b.aim - 5, y, 10, g.line() - y, c);
        rect(b.aim - 2, y, 4, g.line() - y, white);
        box(b.aim, g.line(), 2 * b.reach(), 12, c);
    }
    if (acid && b.warning()) {
        for (int i = -1; i <= 1; i++) {
            if (!(b.parts & (1 << (i + 1))))
                continue;
            float px = std::clamp(b.aim + 71 * i, 35.f, 325.f), py = g.line() - (i ? 128 : 70);
            box(px, py, 54, 24, ink);
            box(px, py, 50, 20, 0x485621);
            text(px, py, "ACID", 1.58f, lime);
            float t = float(b.tick - Boss::lockOn) / Boss::windup;
            float sx = x + i * 42;
            box(sx + (px - sx) * t, y + (py - y) * t, 9, 9, lime);
        }
    } else if (b.warning() || (b.charging() && b.tick >= Boss::strike && b.tick <= Boss::impact)) {
        for (int i = 0; i < b.slams; ++i) {
            float aim = b.strikeX(i);
            float width = 2 * b.reach();
            float top = std::min(y, g.line() - 1);
            rect(aim - width / 2, top, width, g.line() - top + 20, red, 48);
            for (int side : {-1, 1})
                rect(aim + side * b.reach() - 1, top, 3, g.line() - top + 20, red);
            float fill = width * std::min(1.f, float(b.tick - Boss::lockOn) / Boss::windup);
            box(aim, g.line() + 21, width, 6, ink);
            box(aim, g.line() + 21, fill, 4, red);
            box(aim, g.line() - 52, giant ? 48 : 68, 19, ink);
            text(aim, g.line() - 52,
                 giant          ? "SLAM"
                 : b.charging() ? "CHARGE"
                                : "DODGE",
                 1.56f, red);
        }
    }
    if (b.kind == BossKind::Twins)
        return;
    if (acid) {
        box(x, y, 104, 48, ink);
        box(x, y, 84, 38, 0x577432);
        box(x, y - 20, 54, 43, ink);
        box(x, y - 22, 46, 32, 0x9cad44);
        for (int s : {-1, 1}) {
            box(x + 12 * s, y - 24, 15, 12, ink);
            box(x + 12 * s, y - 23, 7, 6, lime);
            box(x + 24 * s, y + 19, 10, 20, 0x8b9b3e);
            box(x + 24 * s, y + 27, 15, 6, ink);
        }
        return;
    }
    if (giant) {
        box(x, y, 258, 58, ink);
        box(x, y, 248, 48, 0x563244);
        box(x, y, 140, 75, ink);
        box(x, y, 130, 67, 0x703949);
        for (int s : {-1, 1}) {
            box(x + 96 * s, y - 22, 58, 35, ink);
            box(x + 96 * s, y - 22, 50, 26, 0x805768);
            for (int j = 0; j < 3; j++) {
                box(x + s * (78 + j * 17), y - 37, 8, 16, muted);
                box(x + s * 43, y - 8 + j * 12, 32, 6, 0xc97961);
            }
            box(x + s * 128, y + 12, 27, 42, ink);
            box(x + s * 128, y + 12, 21, 34, 0x996055);
            box(x + s * 17, y - 28, 22, 6, b.heart ? red : gold);
        }
        if (b.tick >= Boss::strike && b.tick < Boss::strike + 15)
            for (int i = 0; i < b.slams; ++i) {
                float px = b.strikeX(i);
                box(px, g.line() - 8, 50, 50, ink);
                for (int j = -1; j <= 1; ++j)
                    box(px + j * 15, g.line() - 10, 12, 36, 0xc97961);
                box(px, g.line() + 10, 42, 5, gold);
            }
        return;
    }
    if (jug) {
        box(x, y + 5, 96, 44, ink);
        box(x, y + 6, 76, 36, 0x596882);
        for (int s : {-1, 1}) {
            box(x + s * 26, y + 22, 21, 23, ink);
            box(x + s * 26, y + 22, 17, 15, 0x8798ab);
            box(x + s * 26, y - 25, 10, 26, ink);
            box(x + s * 26, y - 30, 6, 12, 0xff8840);
        }
        box(x, y - 16, 40, 41, ink);
        box(x, y - 19, 32, 31, 0xb4e476);
        box(x, y - 26, 38, 16, 0x777e92);
        box(x, y - 14, 35, 10, ink);
        for (int s : {-1, 1})
            box(x + s * 9, y - 14, 9, 4, red);
        if (b.parts != Boss::coreMask) {
            box(x, y + 9, 34, 26, ink);
            box(x, y + 8, 26, 19, 0x7d8ba1);
            box(x, y + 8, 12, 4, ink);
        }
    } else if (b.kind == BossKind::Mother) {
        for (int s : {-1, 1}) {
            for (int i = 0; i < 3; i++) {
                float leg = y - 20 + i * 20;
                box(x + 34 * s, leg, 36, 9, ink);
                box(x + 34 * s, leg, 31, 5, 0xc673c9);
                box(x + 48 * s, leg + 6, 7, 13, 0x823387);
                box(x + 48 * s, leg + 13, 5, 5, lime);
            }
            box(x + 24 * s, y, 21, 45, ink);
            box(x + 24 * s, y, 15, 37, 0x97448e);
            for (int i = -1; i <= 1; i++)
                box(x + 24 * s, y + i * 12, 8, 7, lime);
        }
        box(x, y - 24, 38, 26, ink);
        box(x, y - 26, 31, 19, 0xf2a4d5);
        for (int i = -1; i <= 1; i++)
            box(x + 10 * i, y - 27, 6, 6, ink);
    } else {
        box(x, y, 132, 54, ink);
        box(x, y, 124, 44, 0x585965);
        for (int s : {-1, 1}) {
            box(x + s * 43, y + 27, 24, 13, ink);
            box(x + s * 43, y + 27, 11, 8, muted);
            box(x + s * 59, y + 18, 10, 6, gold);
        }
        for (int i = -2; i <= 2; ++i)
            zombie(x + i * 21, y - 25, Walker, .92f, false, i);
        box(x, y - 17, 128, 8, ink);
        box(x, y - 17, 124, 4, 0xab5532);
    }
}
void drawTarget(const Zombie &z, const Boss &b) {
    auto kind = b.kind;
    float x = z.x, y = z.y;
    bool plate = kind == BossKind::Juggernaut && z.type != BossCore;
    Color c = z.flash > 0 ? white : plate ? gold : kind == BossKind::Mother ? 0xf381d9 : 0xff6047;
    if (kind == BossKind::Twins) {
        int side = z.type == BossLeft ? -1 : 1;
        c = z.flash > 0 ? white : b.enraged() ? red : side < 0 ? sky : gold;
        box(x, y, 38, 42, ink);
        box(x, y + 5, 30, 26, c);
        box(x, y - 11, 34, 29, ink);
        box(x, y - 12, 26, 20, 0xf1dfbc);
        box(x, y - 14, 32, 8, c);
        box(x + side * 7, y - 14, 6, 5, ink);
        box(x - side * 22, y - 16, 16, 5, c);
        for (int s : {-1, 1}) {
            box(x + s * 19, y + 8, 9, 17, ink);
            box(x + s * 19, y + 15, 6, 15, white);
            box(x + s * 7, y + 20, 10, 9, ink);
        }
        if (b.paired() || b.attacker == z.type)
            box(x, y - 30, 18, 4, red);
    } else if (kind == BossKind::Spitter) {
        if (z.type == BossCore) {
            float h = b.warning() ? 32 : 15;
            box(x, y + 6, 36, h, ink);
            box(x, y + 6, 24, h - 7, b.warning() ? red : 0x91344b);
            for (int i = -1; i <= 1; ++i)
                box(x + i * 10, y + 9 - h / 2, 5, 6, white);
        } else {
            c = z.flash > 0 ? white : lime;
            box(x, y, 34, 44, ink);
            box(x, y, 28, 37, 0x497134);
            box(x, y + 4, 22, 24, c);
            box(x - 6, y - 5, 6, 14, white);
        }
    } else if (kind == BossKind::Behemoth && b.heart) {
        for (int s : {-1, 1})
            box(x + s * 10, y - 6, 19, 21, c);
        box(x, y + 7, 27, 12, c);
        box(x, y + 16, 12, 6, c);
        box(x - 10, y - 9, 8, 5, white);
    } else if (plate || kind == BossKind::Convoy || kind == BossKind::Behemoth) {
        box(x, y, 41, 41, ink);
        box(x, y, 35, 35, c);
        box(x, y, 29, 25, 0x493848);
        for (int i = -1; i <= 1; ++i)
            box(x, y + 7 * i, 20, 3, c);
        for (int s : {-1, 1})
            box(x + s * 15, y + 14, 3, 3, white);
    } else {
        box(x, y + 6, 38, 36, ink);
        box(x, y + 6, 30, 28, c);
        box(x, y + 6, 21, 19, ink);
        box(x, y + 6, 12, 10, c);
        box(x - 2, y + 4, 5, 5, white);
    }
    box(x, y + 29, 39, 7, ink);
    rect(x - 17, y + 27, 34.f * z.hp / z.maxHp, 4, c);
}
void bossBanner(Game &g) {
    auto &b = g.boss;
    int64_t hp = 0;
    for (auto &z : g.enemies)
        if (z.type >= BossLeft && (b.kind != BossKind::Spitter || z.type == BossCore))
            hp += z.hp;
    bool plated = b.kind == BossKind::Juggernaut && b.parts != Boss::coreMask;
    if (plated || (b.kind == BossKind::Behemoth && !b.heart))
        hp += b.unit;
    box(180, 113, 284, 30, ink);
    label(180, 108, 1.43f, white, "%s  /  %s", bossNames[int(b.kind)],
          b.followUp          ? (b.kind == BossKind::Juggernaut ? "SECOND CHARGE" : "SECOND SLAM")
          : b.paired()        ? "DOUBLE CHARGE"
          : b.callingFlanks() ? "BOTH DOORS"
          : b.kind == BossKind::Spitter  ? (b.warning() ? "MOUTH X2" : "SACS SLOW ACID")
          : b.kind == BossKind::Twins    ? (b.rageDelay   ? "FINISH NOW"
                                            : b.enraged() ? "ENRAGED"
                                                          : "SPLIT FIRE")
          : b.kind == BossKind::Behemoth ? (b.heart ? "HIT HEART" : "BREAK ARMOR")
          : plated                       ? "BREAK PLATES"
          : b.kind == BossKind::Convoy   ? "BREAK SECTIONS"
                                         : "HIT CORE");
    rect(44, 119, 272, 5, 0x493848);
    rect(44, 119, 272.f * hp / ((b.kind == BossKind::Behemoth ? 4 : 3) * b.unit), 5, red);
}
void battle(Game &g, float fraction) {
    // At high refresh, draw between simulation ticks. Predict steering to avoid input lag.
    const float back = g.fps == 120 && g.time > 0 ? 1 - fraction : 0;
    const float dt = back * step;
    const float player = g.x + (g.nextX() - g.x) * fraction;
    const float gateY = g.boss.active() ? -100 : g.gateY - dt * (g.line() - 48) / 3.3f;
    auto position = [back](Zombie z) {
        z.x += (z.previousX - z.x) * back;
        z.y += (z.previousY - z.y) * back;
        return z;
    };
    // Fit the same visible road below the taller HUD without changing simulation coordinates.
    constexpr float roadTop = 68;
    scaleY = (g.height - hudBottom) / (g.height - roadTop);
    shiftY = hudBottom - roadTop * scaleY;
    offset = g.effects ? g.shake * 16 * std::sin(g.time * 124) : 0;
    road(g.height, g.roadOffset - roadSpeed * dt, g.district());
    buildings(g);
    if (g.laneMode && !g.boss.active())
        drawLane(g);
    for (auto &p : g.puddles) {
        float y = p.y - roadSpeed * dt;
        box(p.x, y, 51, 14, 0x59801b, 210);
        box(p.x, y, 35, 25, 0x59801b, 210);
        for (int k : {-1, 0, 1})
            box(p.x + k * 13, y + 4 * std::sin(g.time * 9 + k), 6, 4, lime);
    }
    if (g.boss.active())
        drawBoss(g, back);
    for (auto &enemy : g.enemies) {
        if (enemy.type == Leaper && enemy.ability > 0) {
            for (int i = 1; i <= 8; i++) {
                float t = i * .125f;
                box(enemy.x + (enemy.aim - enemy.x) * t, enemy.y + (g.line() - enemy.y) * t, 4, 5,
                    red);
            }
            for (int k : {-1, 1})
                box(enemy.aim + 18 * k, g.line(), 4, 30, red);
            box(enemy.aim, g.line() + 21, 39, 4, red);
        }
        auto z = position(enemy);
        if (z.type >= BossLeft)
            drawTarget(z, g.boss);
        else
            zombie(z.x, z.y, z.type, z.r * .1f, z.flash > 0,
                   ((int(g.time * 9) + z.id) & 1) ? 2 : -2);
        if (z.chill)
            box(z.x, z.y + z.r, 16, 3, sky);
        if (z.burn) {
            box(z.x - 4, z.y - 9, 5, 8, 0xff653b);
            box(z.x, z.y - 11, 4, 6 + z.burn % 6, gold);
        }
        if (z.healed > 0)
            text(z.x + 10, z.y - 12, "+", 1.7f, lime);
        if (z.guard >= 0)
            box(z.x, z.y - 14, 12, 2, sky);
        if (z.stun > 0)
            text(z.x, z.y - 17, "Z", 1.3f, sky);
        if (z.hp < z.maxHp && z.type == 2)
            rect(z.x - 12, z.y - 22, 24.f * z.hp / z.maxHp, 2, red);
    }
    // Draw the shield over the pack regardless of enemy pool order.
    for (auto &enemy : g.enemies)
        if (enemy.type == Shield)
            shieldPlate(position(enemy));
    if (g.prop.hits)
        roadObject(g.prop, dt);
    for (auto &b : g.bullets) {
        float x = b.x - b.vx * dt, y = b.y - b.vy * dt;
        box(x, y + 4, b.explosive ? 8 : 4, 14,
            b.explosive    ? 0xff843b
            : b.critical   ? red
            : b.ricochet() ? lime
            : g.weaponSkin ? weapons[g.weaponSkin].accent
            : g.gun.pierce ? sky
                           : gold);
        box(x, y, 2, 9, white);
    }
    for (auto &t : g.traces) {
        if (t.beam) {
            float h = t.y - t.endY;
            rect(t.x - 6, t.endY, 12, h, cards[Railgun].color, 160);
            rect(t.x - 2, t.endY, 4, h, white);
        } else {
            for (int i = 0; i <= 16; ++i) {
                float u = i / 16.f, jitter = (i % 8 < 4 ? i % 4 : 4 - i % 4) - 2;
                box(t.x + (t.endX - t.x) * u + jitter, t.y + (t.endY - t.y) * u - jitter, 5, 5,
                    i >= 6 && i <= 10 ? 0xfffca8 : cards[Electric].color);
            }
        }
    }
    if (g.effects)
        for (auto &ring : g.rings)
            shockwave(ring);
    if (g.crate.hits) {
        auto crate = g.crate;
        crate.y -= dt * roadSpeed;
        drawCrate(crate);
    }
    for (auto &s : g.sparks)
        box(s.x - s.vx * dt, s.y - s.vy * dt, s.life * 15, s.life * 15, s.color);
    for (auto &n : g.numbers)
        label(n.x, n.y + dt * 54, n.critical ? 1.8f : 1.3f, n.critical ? red : white, "%d",
              n.value);
    if (gateY > 0) {
        if (g.right < 0)
            gate(g, 180, gateY, g.left, sky, true);
        else {
            gate(g, 99, gateY, g.left, sky, player < 180);
            gate(g, 261, gateY, g.right, gold, player >= 180);
        }
    }
    if (g.goldTime > 0)
        text(g.goldX, std::max(106.f, g.goldY - 35 * (1 - g.goldTime)), "+1", 2, gold);
    for (const auto &chest : g.chests) {
        if (chest.hits)
            drawChest(chest, chest.y - dt * roadSpeed);
        if (chest.rewardTime > 0) {
            float y = chest.y - 30 - (1.2f - chest.rewardTime) * 28;
            box(chest.x, y, 96, 19, ink);
            label(chest.x, y, 1.55f, gold, "+%d COINS", chest.reward);
        }
    }
    // Keep contact threats visible even while the gate is over the player.
    if (gateY > g.line() - 155) {
        for (auto &enemy : g.enemies) {
            auto z = position(enemy);
            if (z.y > g.line() - 105 && std::abs(z.y - gateY) < 40) {
                zombie(z.x, z.y, z.type, z.r * .1f, z.flash > 0, 1);
                if (z.type == Shield)
                    shieldPlate(z);
            }
        }
    }
    float lift = 0;
    if (g.prop.hits && g.prop.type == Barricade) {
        float t = (g.prop.y - roadSpeed * dt - g.line()) / 22;
        float overlap =
            std::clamp((g.prop.width() + 10 - std::abs(player - g.prop.x)) / 12, 0.f, 1.f);
        lift = 12 * overlap * std::max(0.f, 1 - t * t);
        if (lift > 0)
            box(player, g.line() + 13, 25, 6, ink, 150);
    }
    if (g.armor) {
        for (int s : {-1, 1})
            box(player + 20 * s, g.line() - lift, 3, 29, sky);
        box(player, g.line() - lift + 14, 42, 3, sky);
        if (g.armor > 1)
            label(player, g.line() - lift + 25, 1.35f, sky, "X%d", g.armor);
    }
    if (g.immune > 0)
        box(player, g.line() - lift, 37, 37, red, 140);
    hero(player, g.line() - lift, g.cool + 0.032f - 1 / g.gun.rate, g.gun.tier(), g.color,
         g.weaponSkin);
    offset = 0;
    scaleY = 1;
    shiftY = 0;
    rect(0, 0, 360, hudBottom, ink);
    label(60, 28, 2, white, "%06d", g.score);
    label(168, 28, 1.8f, lime, "WAVE %d", g.waves.level);
    label(265, 28, 1.65f, white, "%d HP", g.hp);
    rect(225, 40, 80, 6, 0x453747);
    rect(225, 40, g.hp * .8f, 6, g.hp > 30 ? lime : red);
    for (int x : {319, 329})
        rect(x, 22, 6, 26, white);
    if (g.streak >= 2) {
        Color c = g.multiplier() == 5 ? red : gold;
        label(60, 43, 1.28f, c, "%d KILLS X%d", g.streak, g.multiplier());
        rect(14, 50, 92 * g.streakTime / chainWindow, 2, c);
    }
    if (g.bonus > 0)
        perkText(g, g.selected, 168, 43, 1.5f, lime);
    else if (g.laneMode && !g.boss.active() && g.lane.items[0] < 0)
        text(168, 43, "LANE MAX", 1.28f, sky);
    else if (g.laneMode && !g.boss.active())
        label(168, 43, 1.28f, sky, "%s %d HITS", labels[g.lane.items[0]], g.lane.remaining);
    else if (g.crate.boost > 0)
        label(168, 43, 1.35f, g.crate.spread ? sky : gold, "%s  %dS",
              g.crate.spread ? "+2 SHOTS" : "X2 DAMAGE", int(std::ceil(g.crate.boost)));
    coin(317, 46);
    label(340, 46, g.runCoins >= 1000 ? 1.03f : 1.28f, gold, "%d", g.runCoins);
    weaponPanel(g);
    for (int i = 0; i < g.mods.taken; ++i) {
        float x = i ? 343 : 17;
        box(x, 111, 22, 25, ink);
        emblem(x, 111, cards[g.mods.deck[i]], 2);
    }
    if (g.boss.active())
        bossBanner(g);
    else if (g.victory > 0) {
        box(180, 112, 282, 26, ink);
        label(180, 112, 1.46f, sky, "BOSS DOWN  +%d COINS  ARMOR %d/3",
              3 * chestRewards[g.difficulty], g.armor);
    } else if (Boss::due(g.waves.level + 1) && g.waves.elapsed >= 17) {
        box(180, 112, 282, 26, ink);
        label(180, 112, 1.65f, red, "BOSS  /  %s  %d", bossNames[int(Boss::at(g.waves.level + 1))],
              int(std::ceil(20 - g.waves.elapsed)));
    } else if (g.waves.upcoming || g.waves.event) {
        bool warning = g.waves.upcoming != Ordinary;
        const char *name = eventNames[warning ? g.waves.upcoming : g.waves.event];
        Color accent = warning ? gold : red;
        float y = hudBottom + 11;
        box(180, y, 252, 21, ink, 235);
        for (int k : {-1, 1})
            box(180 + k * 124, y, 4, 21, accent);
        label(180, y, 1.48f, accent, warning ? "NEXT  %s  %d" : "%s  %d", name,
              int(std::ceil(20 - g.waves.elapsed)));
    }
    if (g.waves.elapsed < 1.3f && !g.boss.active())
        label(180, g.center() - 75, 3.3f, gold, "WAVE %d", g.waves.level);
    if (g.waves.level % 5 == 1 && g.waves.elapsed < 2.2f) {
        auto &d = districts[g.district()];
        float y = g.victory > 0 ? 138 : 111;
        box(180, y, 250, 22, ink, 215);
        text(180, y, d.name, 1.83f, d.light);
    }
}
} // namespace
void initGraphics() {
    GLuint vs = shader(GL_VERTEX_SHADER, R"(#version 300 es
layout(location=0) in vec4 bounds;
layout(location=1) in vec4 tint;
uniform vec2 size;
out lowp vec4 color;
void main(){
    vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1);
    vec2 xy=(bounds.xy+p*bounds.zw)/size;
    gl_Position=vec4(xy*vec2(2,-2)+vec2(-1,1),0,1);
    color=tint.bgra;
})");
    GLuint fs = shader(GL_FRAGMENT_SHADER, R"(#version 300 es
precision mediump float;
in lowp vec4 color;
out vec4 frag;
void main(){frag=color;})");
    program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    extent = glGetUniformLocation(program, "size");
    glUseProgram(program);
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Quad), nullptr);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Quad), (void *)16);
    for (int i : {0, 1}) {
        glEnableVertexAttribArray(i);
        glVertexAttribDivisor(i, 1);
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(16 / 255.f, 25 / 255.f, 40 / 255.f, 1);
}
void draw(Game &g, int w, int h, [[maybe_unused]] const Metrics &m, float fraction) {
    count = 0;
    if (g.screen == Screen::Play)
        battle(g, fraction);
    else
        menu(g);
#ifndef NDEBUG
    if (g.stats) {
        rect(6, hudBottom + 4, 232, 69, ink, 235);
        label(122, hudBottom + 17, 1.32f, sky, "%.1f FPS  %.2f MS FRAME", m.fps, m.frame);
        label(122, hudBottom + 38, 1.32f, white, "CPU MS SIM %.2f GL %.2f", m.simulation,
              m.submission);
        label(122, hudBottom + 59, 1.32f, lime, "Z %d B %d FX %d DRAW 1", g.enemies.count,
              g.bullets.count, g.sparks.count);
    }
#endif
    glViewport(0, 0, w, h);
    glClear(GL_COLOR_BUFFER_BIT);
    glUniform2f(extent, 360, g.height);
    glBufferData(GL_ARRAY_BUFFER, count * sizeof(Quad), batch, GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, count);
}
} // namespace mile
