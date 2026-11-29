#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr int SCREEN_W = 1280;
constexpr int SCREEN_H = 720;
constexpr int RASTER_W = 640;
constexpr int RASTER_H = 360;
constexpr float PI = 3.14159265f;

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
};

inline float dot3(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross3(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float len3(const Vec3& v) { return std::sqrt(dot3(v, v)); }
inline Vec3 norm3(const Vec3& v) {
    float l = len3(v);
    return (l > 1e-5f) ? v * (1.0f / l) : Vec3{0, 1, 0};
}

struct Color4 { uint8_t r, g, b, a; };

enum MaterialId { MAT_NONE = -1, MAT_MIST = 0, MAT_STONE = 1, MAT_GRASS = 2, MAT_CLOTH = 3, MAT_GOLD = 4, MAT_PRISM = 5, MAT_COUNT = 6 };

struct Tri3D {
    Vec3 v0, v1, v2;
    Color4 col;
    bool unlit = false;
    float u0 = 0, v0t = 0, u1 = 0, v1t = 0, u2 = 0, v2t = 0;
    int material = MAT_NONE;
};

struct ScreenTri {
    float x0, y0, x1, y1, x2, y2;
    float depth;
    Color4 col;
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0, u2 = 0, v2 = 0;
    int material = MAT_NONE;
    float z0 = 1.0f, z1 = 1.0f, z2 = 1.0f;
};

SDL_Texture* gFrameTexture = nullptr;
int gAtlasWidth = 0, gAtlasHeight = 0;
std::vector<uint8_t> gAtlasPixels;
std::vector<uint8_t> gFramePixels;
std::vector<float> gDepthBuffer;

// ---------------- BUILT-IN 5x7 PIXEL FONT (NO .TTF NEEDED) ----------------
const uint8_t* glyph5x7(char c) {
    if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    static const uint8_t SPACE[7] = {0,0,0,0,0,0,0};
    static const uint8_t QUEST[7] = {14,17,2,4,4,0,4};
    static const uint8_t EXCLAIM[7] = {4,4,4,4,4,0,4};
    static const uint8_t DOT[7] = {0,0,0,0,0,0,4};
    static const uint8_t COMMA[7] = {0,0,0,0,0,4,8};
    static const uint8_t COLON[7] = {0,4,0,0,0,4,0};
    static const uint8_t DASH[7] = {0,0,0,31,0,0,0};
    static const uint8_t SLASH[7] = {1,2,4,4,8,16,0};
    static const uint8_t LPAREN[7] = {2,4,8,8,8,4,2};
    static const uint8_t RPAREN[7] = {8,4,2,2,2,4,8};
    static const uint8_t APOS[7] = {4,4,8,0,0,0,0};
    static const uint8_t DIGITS[10][7] = {
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,6,8,16,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},
        {14,16,30,17,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14}
    };
    static const uint8_t LETTERS[26][7] = {
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
        {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {14,17,16,14,1,17,14},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
    };
    if (c >= 'A' && c <= 'Z') return LETTERS[c - 'A'];
    if (c >= '0' && c <= '9') return DIGITS[c - '0'];
    switch (c) {
        case '!': return EXCLAIM; case '?': return QUEST; case '.': return DOT;
        case ',': return COMMA;   case ':': return COLON; case '-': return DASH;
        case '/': return SLASH;   case '(': return LPAREN; case ')': return RPAREN;
        case '\'': return APOS;
        default: return SPACE;
    }
}

void drawText(SDL_Renderer* ren, int x, int y, int scale, Color4 col, const std::string& text) {
    SDL_SetRenderDrawColor(ren, col.r, col.g, col.b, col.a);
    int cx = x;
    for (char ch : text) {
        if (ch == '\n') { y += 9 * scale; cx = x; continue; }
        const uint8_t* g = glyph5x7(ch);
        for (int row = 0; row < 7; ++row) {
            for (int colBit = 0; colBit < 5; ++colBit) {
                if (g[row] & (1 << (4 - colBit))) {
                    SDL_Rect r{cx + colBit * scale, y + row * scale, scale, scale};
                    SDL_RenderFillRect(ren, &r);
                }
            }
        }
        cx += 6 * scale;
    }
}

// ---------------- PROCEDURAL SDL2 SYNTHESIZER ----------------
struct SynthVoice {
    bool active = false;
    float phase = 0.0f;
    float freq = 440.0f;
    float freqSlide = 0.0f;
    float life = 0.0f;
    float maxLife = 0.2f;
    float vol = 0.25f;
    int wave = 0; // 0=square, 1=sine, 2=noise
};

struct AudioState {
    SynthVoice voices[8];
    uint32_t rng = 0x12345678u;
    void trigger(float freq, float slide, float dur, float vol, int wave) {
        for (auto& v : voices) {
            if (!v.active) {
                v.active = true; v.phase = 0.0f; v.freq = freq;
                v.freqSlide = slide; v.life = 0.0f; v.maxLife = dur;
                v.vol = vol; v.wave = wave;
                return;
            }
        }
    }
} gAudio;

void audioCallback(void*, Uint8* stream, int len) {
    auto* out = reinterpret_cast<int16_t*>(stream);
    int samples = len / int(sizeof(int16_t));
    constexpr float dt = 1.0f / 44100.0f;
    for (int i = 0; i < samples; ++i) {
        float mix = 0.0f;
        for (auto& v : gAudio.voices) {
            if (!v.active) continue;
            v.life += dt;
            if (v.life >= v.maxLife) { v.active = false; continue; }
            float env = 1.0f - (v.life / v.maxLife);
            v.freq += v.freqSlide * dt;
            if (v.freq < 40.0f) v.freq = 40.0f;
            v.phase += v.freq * dt;
            if (v.phase >= 1.0f) v.phase -= 1.0f;
            float s = 0.0f;
            if (v.wave == 0) s = (v.phase < 0.5f) ? 1.0f : -1.0f;
            else if (v.wave == 1) s = std::sin(v.phase * 2.0f * PI);
            else {
                gAudio.rng = gAudio.rng * 1664525u + 1013904223u;
                s = (float(gAudio.rng & 0xFFFF) / 32768.0f) - 1.0f;
            }
            mix += s * env * v.vol;
        }
        mix = std::max(-0.9f, std::min(0.9f, mix));
        out[i] = static_cast<int16_t>(mix * 22000.0f);
    }
}

void playSfx(int id) {
    if (id == 0) gAudio.trigger(320.0f, 950.0f, 0.16f, 0.25f, 0);        // Jump
    else if (id == 1) {                                                  // Shard
        gAudio.trigger(660.0f, 0.0f, 0.12f, 0.25f, 1);
        gAudio.trigger(990.0f, 200.0f, 0.22f, 0.25f, 1);
    } else if (id == 2) gAudio.trigger(240.0f, -500.0f, 0.18f, 0.30f, 2);// Dash/Hit
    else if (id == 3) {                                                  // Powerup
        gAudio.trigger(440.0f, 600.0f, 0.25f, 0.25f, 0);
        gAudio.trigger(880.0f, 400.0f, 0.35f, 0.25f, 1);
    } else if (id == 4) gAudio.trigger(160.0f, -300.0f, 0.28f, 0.35f, 0);// Hurt
}

// ---------------- 3D RASTERIZER & MESH BUILDERS ----------------
void addQuad(std::vector<Tri3D>& out, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color4 col, bool unlit = false) {
    out.push_back({a, b, c, col, unlit});
    out.push_back({a, c, d, col, unlit});
}

void addBox(std::vector<Tri3D>& out, Vec3 center, Vec3 half, Color4 topCol, Color4 sideCol) {
    Vec3 p[8] = {
        {center.x - half.x, center.y - half.y, center.z - half.z},
        {center.x + half.x, center.y - half.y, center.z - half.z},
        {center.x + half.x, center.y + half.y, center.z - half.z},
        {center.x - half.x, center.y + half.y, center.z - half.z},
        {center.x - half.x, center.y - half.y, center.z + half.z},
        {center.x + half.x, center.y - half.y, center.z + half.z},
        {center.x + half.x, center.y + half.y, center.z + half.z},
        {center.x - half.x, center.y + half.y, center.z + half.z}
    };
    addQuad(out, p[3], p[2], p[6], p[7], topCol); // Top
    addQuad(out, p[4], p[5], p[1], p[0], sideCol); // Bottom
    addQuad(out, p[0], p[1], p[2], p[3], sideCol); // Back
    addQuad(out, p[5], p[4], p[7], p[6], sideCol); // Front
    addQuad(out, p[4], p[0], p[3], p[7], sideCol); // Left
    addQuad(out, p[1], p[5], p[6], p[2], sideCol); // Right
}


Color4 tint(Color4 c, float k) {
    auto cv = [k](uint8_t v) { return uint8_t(std::max(0.0f, std::min(255.0f, float(v) * k))); };
    return {cv(c.r), cv(c.g), cv(c.b), c.a};
}

void addMaterialTri(std::vector<Tri3D>& out, Vec3 a, Vec3 b, Vec3 c, Color4 col, int material,
                    float au, float av, float bu, float bv, float cu, float cv, bool unlit = false) {
    out.push_back({a, b, c, col, unlit, au, av, bu, bv, cu, cv, material});
}

void addMaterialQuad(std::vector<Tri3D>& out, Vec3 a, Vec3 b, Vec3 c, Vec3 d,
                     Color4 col, int material, bool unlit = false) {
    addMaterialTri(out, a, b, c, col, material, 0, 0, 1, 0, 1, 1, unlit);
    addMaterialTri(out, a, c, d, col, material, 0, 0, 1, 1, 0, 1, unlit);
}

void addEllipsoid(std::vector<Tri3D>& out, Vec3 center, Vec3 radius, Color4 col,
                  int material = MAT_NONE, int rings = 5, int segments = 9, bool unlit = false) {
    for (int y = 0; y < rings; ++y) {
        float lat0 = -PI * 0.5f + PI * float(y) / float(rings);
        float lat1 = -PI * 0.5f + PI * float(y + 1) / float(rings);
        for (int x = 0; x < segments; ++x) {
            float lon0 = 2.0f * PI * float(x) / float(segments);
            float lon1 = 2.0f * PI * float(x + 1) / float(segments);
            auto point = [&](float lat, float lon) {
                return Vec3{center.x + std::cos(lat) * std::cos(lon) * radius.x,
                            center.y + std::sin(lat) * radius.y,
                            center.z + std::cos(lat) * std::sin(lon) * radius.z};
            };
            Vec3 a = point(lat0, lon0), b = point(lat1, lon0);
            Vec3 c = point(lat1, lon1), d = point(lat0, lon1);
            float variation = 0.94f + 0.06f * float((x * 7 + y * 3) % 5) / 4.0f;
            Color4 face = tint(col, variation);
            float u0 = float(x) / segments, u1 = float(x + 1) / segments;
            float v0 = float(y) / rings, v1 = float(y + 1) / rings;
            addMaterialTri(out, a, b, c, face, material, u0, v0, u0, v1, u1, v1, unlit);
            addMaterialTri(out, a, c, d, face, material, u0, v0, u1, v1, u1, v0, unlit);
        }
    }
}

void addTube(std::vector<Tri3D>& out, Vec3 a, Vec3 b, float radius, Color4 col,
             int material = MAT_NONE, int sides = 7) {
    Vec3 axis = norm3(b - a);
    Vec3 reference = (std::fabs(axis.y) < 0.9f) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    Vec3 u = norm3(cross3(axis, reference));
    Vec3 v = norm3(cross3(axis, u));
    for (int i = 0; i < sides; ++i) {
        float t0 = 2.0f * PI * float(i) / sides;
        float t1 = 2.0f * PI * float(i + 1) / sides;
        Vec3 r0 = u * (std::cos(t0) * radius) + v * (std::sin(t0) * radius);
        Vec3 r1 = u * (std::cos(t1) * radius) + v * (std::sin(t1) * radius);
        Vec3 p0 = a + r0, p1 = a + r1, p2 = b + r1, p3 = b + r0;
        addMaterialQuad(out, p0, p1, p2, p3, tint(col, 0.92f + 0.08f * float(i % 3) / 2.0f), material);
    }
    addEllipsoid(out, a, {radius, radius, radius}, col, material, 4, 7);
    addEllipsoid(out, b, {radius, radius, radius}, col, material, 4, 7);
}

void addCloudCluster(std::vector<Tri3D>& out, Vec3 center, float scale, Color4 col) {
    addEllipsoid(out, center, {scale * 1.25f, scale * 0.42f, scale * 0.68f}, col, MAT_MIST, 3, 7);
    addEllipsoid(out, center + Vec3{-scale * 0.62f, scale * 0.13f, 0}, {scale * 0.66f, scale * 0.47f, scale * 0.58f}, tint(col, 1.05f), MAT_MIST, 3, 7);
    addEllipsoid(out, center + Vec3{scale * 0.50f, scale * 0.18f, scale * 0.04f}, {scale * 0.76f, scale * 0.54f, scale * 0.60f}, tint(col, 1.08f), MAT_MIST, 3, 7);
    addEllipsoid(out, center + Vec3{scale * 0.03f, scale * 0.30f, -scale * 0.10f}, {scale * 0.55f, scale * 0.54f, scale * 0.50f}, tint(col, 1.12f), MAT_MIST, 3, 7);
}


void addDiamond(std::vector<Tri3D>& out, Vec3 c, float r, float h, float rotY, Color4 col) {
    Vec3 top{c.x, c.y + h, c.z};
    Vec3 bot{c.x, c.y - h, c.z};
    Vec3 ring[4];
    for (int i = 0; i < 4; ++i) {
        float a = rotY + i * (PI * 0.5f);
        ring[i] = {c.x + std::cos(a) * r, c.y, c.z + std::sin(a) * r};
    }
    for (int i = 0; i < 4; ++i) {
        int n = (i + 1) % 4;
        out.push_back({top, ring[n], ring[i], col, false});
        out.push_back({bot, ring[i], ring[n], col, false});
    }
}

// ---------------- GAME ENTITIES ----------------
struct Platform {
    Vec3 pos, half;
    Color4 top, side;
    bool moving = false;
    Vec3 basePos;
    float ampX = 0, ampY = 0, speed = 1.0f;
};

struct StarShard { Vec3 pos; bool collected = false; bool isMedal = false; };
struct PowerOrb { Vec3 pos; int type; float cooldown = 0; }; // 1=Gale Spark, 2=Cirrus Veil
struct Enemy { Vec3 pos, home; float dir = 1.0f; bool alive = true; float bob = 0; };

enum class GameMode { TITLE, CUTSCENE, PLAY, VICTORY };
enum class PowerUp { NONE = 0, GALE = 1, CIRRUS = 2 };

struct GameWorld {
    GameMode mode = GameMode::TITLE;
    int cutStep = 0;
    float time = 0.0f;

    Vec3 playerPos{0, 2.5f, 0};
    Vec3 playerVel{0, 0, 0};
    float playerYaw = 0.0f;
    bool grounded = false;
    float coyoteTimer = 0.0f;
    float dashTimer = 0.0f;
    int airDashesLeft = 1;
    float swordTimer = 0.0f;
    float swordCooldown = 0.0f;
    float hurtTimer = 0.0f;
    bool bossHitThisSwing = false;
    int hp = 5;
    int shards = 0;
    PowerUp power = PowerUp::NONE;
    Vec3 scarfTrail[4]{};

    float camYaw = 0.0f;
    float camPitch = 0.36f;
    Vec3 camPos{0, 6, -12};
    std::string pipHint = "COLLECT 8 STAR SHARDS AND DEFEAT THE SHRINE GUARDIAN!";
    float hintTimer = 6.0f;

    // Shrine guardian on the summit
    Vec3 bossPos{0, 14.2f, 72.0f};
    float bossVelY = 0.0f;
    int bossHp = 3;
    float bossTimer = 0.0f;
    float bossHurtFlash = 0.0f;

    std::vector<Platform> plats;
    std::vector<StarShard> items;
    std::vector<PowerOrb> orbs;
    std::vector<Enemy> enemies;

    void resetWorld() {
        time = 0; playerPos = {0, 2.5f, 0}; playerVel = {0, 0, 0};
        playerYaw = 0; grounded = false; hp = 5; shards = 0;
        power = PowerUp::NONE; dashTimer = 0; airDashesLeft = 1;
        swordTimer = 0; swordCooldown = 0; hurtTimer = 0; bossHitThisSwing = false;
        for (auto& s : scarfTrail) s = playerPos;
        camYaw = 0; camPitch = 0.35f;
        bossPos = {0, 14.0f, 72.0f}; bossVelY = 0; bossHp = 3; bossTimer = 0; bossHurtFlash = 0;
        pipHint = "HOLD B/SHIFT + JUMP FOR A LONG JUMP! TAP Y/Q FOR HINTS";
        hintTimer = 6.0f;

        plats.clear(); items.clear(); orbs.clear(); enemies.clear();

        // 1A: Cloudgarden Landing
        plats.push_back({{0, 0, 0}, {7, 1.0f, 7}, {139, 210, 199, 255}, {111, 150, 180, 255}});
        plats.push_back({{-5.5f, 2.0f, 3.0f}, {1.6f, 1.2f, 1.6f}, {224, 243, 255, 255}, {157, 191, 218, 255}}); // Mist-tree canopy
        plats.push_back({{5.0f, 1.8f, -2.0f}, {2.0f, 1.0f, 2.0f}, {213, 235, 248, 255}, {133, 165, 193, 255}});

        // 1B: Windspire Bridges (moving platforms)
        plats.push_back({{0, 1.0f, 12.0f}, {2.5f, 0.6f, 2.5f}, {177, 220, 245, 255}, {113, 164, 198, 255}, true, {0,1.0f,12.0f}, 3.5f, 0, 1.4f});
        plats.push_back({{0, 2.5f, 21.0f}, {4.5f, 0.8f, 4.5f}, {133, 208, 194, 255}, {108, 151, 181, 255}});
        plats.push_back({{-7.5f, 4.0f, 21.0f}, {2.5f, 0.6f, 2.5f}, {193, 225, 242, 255}, {125, 164, 190, 255}});
        plats.push_back({{8.0f, 4.5f, 21.0f}, {2.5f, 0.6f, 2.5f}, {169, 219, 246, 255}, {104, 153, 188, 255}});

        // 1C: Cirrus Stepstones
        plats.push_back({{0, 4.0f, 31.0f}, {2.2f, 0.6f, 2.2f}, {177, 228, 252, 255}, {108, 164, 197, 255}});
        plats.push_back({{0, 5.5f, 38.0f}, {2.2f, 0.6f, 2.2f}, {205, 234, 250, 255}, {119, 168, 198, 255}, true, {0,5.5f,38.0f}, 0, 1.8f, 1.8f});
        plats.push_back({{0, 7.5f, 46.0f}, {5.0f, 0.8f, 4.0f}, {143, 215, 204, 255}, {111, 155, 183, 255}});
        plats.push_back({{0, 9.5f, 55.5f}, {2.4f, 0.6f, 2.4f}, {201, 233, 250, 255}, {115, 168, 199, 255}});

        // 1D: Cloudheart Shrine (Guardian Arena)
        plats.push_back({{0, 11.0f, 72.0f}, {10.5f, 1.2f, 10.5f}, {229, 243, 251, 255}, {129, 165, 195, 255}});
        // Torii Pillars
        plats.push_back({{-4.0f, 14.5f, 62.5f}, {0.6f, 2.8f, 0.6f}, {225, 236, 249, 255}, {116, 154, 191, 255}});
        plats.push_back({{ 4.0f, 14.5f, 62.5f}, {0.6f, 2.8f, 0.6f}, {225, 236, 249, 255}, {116, 154, 191, 255}});
        plats.push_back({{ 0.0f, 17.5f, 62.5f}, {5.6f, 0.5f, 0.7f}, {240, 222, 170, 255}, {154, 165, 183, 255}});

        // Collectibles (8 Sky Shards + 1 secret Cloudheart Medal)
        items.push_back({{-5.5f, 4.2f, 3.0f}, false, false});
        items.push_back({{ 5.0f, 3.8f,-2.0f}, false, false});
        items.push_back({{ 0.0f, 2.7f, 12.0f}, false, false});
        items.push_back({{-7.5f, 5.8f, 21.0f}, false, false});
        items.push_back({{ 8.0f, 6.2f, 21.0f}, false, false});
        items.push_back({{ 0.0f, 5.8f, 31.0f}, false, false});
        items.push_back({{ 0.0f, 9.5f, 46.0f}, false, false});
        items.push_back({{ 0.0f, 11.4f,55.5f}, false, false});
        items.push_back({{ 0.0f, 19.2f,62.5f}, false, true}); // Secret Chrono Medal atop Torii!

        // Gale Spark and Cirrus Veil power-up cores
        orbs.push_back({{-2.5f, 2.1f, 3.5f}, 1, 0});  // Gale Spark near Village
        orbs.push_back({{ 2.5f, 4.3f, 21.0f}, 2, 0}); // Cirrus Veil on Isle 1B
        orbs.push_back({{-3.2f, 9.4f, 46.0f}, 1, 0}); // Gale Spark before Summit

        // Cloudling patrols
        enemies.push_back({{0, 4.2f, 21.0f}, {0, 4.2f, 21.0f}, 1.0f, true, 0});
        enemies.push_back({{-2.5f, 9.1f, 46.0f}, {-2.5f, 9.1f, 46.0f}, -1.0f, true, 1.5f});
    }
};

void addFloatingIsland(std::vector<Tri3D>& out, const Platform& p, float detail = 1.0f) {
    const Vec3 c = p.pos;
    const float topY = c.y + p.half.y;
    const float lowY = c.y - p.half.y;
    Vec3 upper[8], lower[8], bottom[8];
    for (int i = 0; i < 8; ++i) {
        float a = 2.0f * PI * float(i) / 8.0f;
        float cs = std::cos(a), sn = std::sin(a);
        upper[i] = {c.x + cs * p.half.x, topY, c.z + sn * p.half.z};
        lower[i] = {c.x + cs * p.half.x * 0.88f, lowY, c.z + sn * p.half.z * 0.88f};
        bottom[i] = {c.x + cs * p.half.x * 0.44f, lowY - 1.0f - 0.12f * detail, c.z + sn * p.half.z * 0.44f};
    }
    Vec3 topCenter{c.x, topY, c.z};
    for (int i = 0; i < 8; ++i) {
        int n = (i + 1) % 8;
        const float a = 2.0f * PI * float(i) / 8.0f;
        auto uv = [&](Vec3 q) {
            return std::pair<float,float>{0.5f + (q.x - c.x) / std::max(0.1f, 2.0f * p.half.x),
                                          0.5f + (q.z - c.z) / std::max(0.1f, 2.0f * p.half.z)};
        };
        auto ui = uv(upper[i]), un = uv(upper[n]);
        addMaterialTri(out, topCenter, upper[n], upper[i], p.top, MAT_GRASS,
                       0.5f, 0.5f, un.first, un.second, ui.first, ui.second);
        addMaterialQuad(out, upper[i], upper[n], lower[n], lower[i], p.side, MAT_STONE);
        addMaterialQuad(out, lower[i], lower[n], bottom[n], bottom[i], tint(p.side, 0.82f), MAT_STONE);
        Vec3 tip{c.x + 0.05f * std::cos(a), lowY - 1.8f, c.z + 0.05f * std::sin(a)};
        addMaterialTri(out, bottom[i], bottom[n], tip, tint(p.side, 0.68f), MAT_STONE,
                       0.5f, 0.0f, 1.0f, 0.0f, 0.5f, 1.0f);
    }
    // Cloud wisps under the floating landmass make its silhouette feel buoyant.
    addCloudCluster(out, c + Vec3{0, lowY - c.y - 0.45f, 0}, std::min(p.half.x, p.half.z) * 0.40f,
                    {218, 239, 255, 255});
    if (detail > 0.5f && p.half.x > 3.0f) {
        for (int i = 0; i < 7; ++i) {
            float a = float(i) * 0.897f;
            float rx = std::cos(a) * p.half.x * 0.50f;
            float rz = std::sin(a) * p.half.z * 0.50f;
            addEllipsoid(out, {c.x + rx, topY + 0.035f, c.z + rz}, {0.18f, 0.045f, 0.12f},
                         (i % 2) ? Color4{151, 218, 190, 255} : Color4{190, 233, 214, 255}, MAT_GRASS, 4, 7);
        }
    }
}

Vec3 playerPoint(const GameWorld& w, float x, float y, float z) {
    float c = std::cos(w.playerYaw), sn = std::sin(w.playerYaw);
    return w.playerPos + Vec3{x * c + z * sn, y, z * c - x * sn};
}

void addHeroModel(std::vector<Tri3D>& out, const GameWorld& w) {
    const float bob = w.grounded ? std::fabs(std::sin(w.time * 8.0f)) * 0.025f : 0.0f;
    auto P = [&](float x, float y, float z) { return playerPoint(w, x, y + bob, z); };
    Color4 coat{124, 184, 245, 255}, coatLight{205, 231, 255, 255}, navy{34, 58, 98, 255};
    Color4 gold{220, 177, 91, 255}, skin{242, 202, 177, 255}, hair{35, 51, 78, 255};
    if (w.power == PowerUp::GALE) coat = {83, 204, 244, 255};
    if (w.power == PowerUp::CIRRUS) coat = {194, 219, 248, 255};

    // Boots and legs get a small readable stride while grounded, then tuck slightly in the air.
    const float stride = w.grounded
        ? std::sin(w.time * 10.5f) * 0.15f * std::min(1.0f, std::sqrt(w.playerVel.x*w.playerVel.x + w.playerVel.z*w.playerVel.z) / 3.0f)
        : 0.07f;
    addEllipsoid(out, P(-0.19f, 0.13f, 0.10f + stride), {0.17f, 0.13f, 0.28f}, navy, MAT_CLOTH);
    addEllipsoid(out, P( 0.19f, 0.13f, 0.10f - stride), {0.17f, 0.13f, 0.28f}, navy, MAT_CLOTH);
    addTube(out, P(-0.18f, 0.22f, stride * 0.55f), P(-0.19f, 0.72f, 0), 0.105f, navy, MAT_CLOTH, 8);
    addTube(out, P( 0.18f, 0.22f,-stride * 0.55f), P( 0.19f, 0.72f, 0), 0.105f, navy, MAT_CLOTH, 8);
    addEllipsoid(out, P(-0.19f, 0.48f, stride * 0.35f), {0.14f, 0.20f, 0.15f}, {57, 86, 133, 255}, MAT_CLOTH);
    addEllipsoid(out, P( 0.19f, 0.48f,-stride * 0.35f), {0.14f, 0.20f, 0.15f}, {57, 86, 133, 255}, MAT_CLOTH);
    addTube(out, P(-0.18f, 0.23f, 0.17f), P(-0.18f, 0.34f, 0.17f), 0.025f, gold, MAT_GOLD, 6);
    addTube(out, P( 0.18f, 0.23f, 0.17f), P( 0.18f, 0.34f, 0.17f), 0.025f, gold, MAT_GOLD, 6);

    // Torso is layered rather than a single cuboid; the fabric material carries a subtle cloud weave.
    addEllipsoid(out, P(0, 1.03f, 0), {0.37f, 0.48f, 0.27f}, coat, MAT_CLOTH, 8, 14);
    addEllipsoid(out, P(0, 1.24f, 0.015f), {0.38f, 0.25f, 0.275f}, coatLight, MAT_CLOTH, 7, 14);
    addEllipsoid(out, P(0, 0.72f, 0.015f), {0.34f, 0.13f, 0.265f}, navy, MAT_CLOTH);
    addTube(out, P(-0.32f, 0.80f, 0.05f), P(0.32f, 0.80f, 0.05f), 0.035f, gold, MAT_GOLD, 10);
    addEllipsoid(out, P(0, 0.81f, 0.29f), {0.09f, 0.09f, 0.035f}, gold, MAT_GOLD, 6, 10);
    addEllipsoid(out, P(0, 0.81f, 0.33f), {0.035f, 0.045f, 0.018f}, {181, 54, 91, 255}, MAT_NONE, 6, 8);

    // Sleeves, gloves, and shoulders.
    addEllipsoid(out, P(-0.40f, 1.37f, 0), {0.19f, 0.19f, 0.20f}, coatLight, MAT_CLOTH);
    addEllipsoid(out, P( 0.40f, 1.37f, 0), {0.19f, 0.19f, 0.20f}, coatLight, MAT_CLOTH);
    addTube(out, P(-0.42f, 1.34f, 0), P(-0.52f, 0.98f, 0.10f), 0.115f, coat, MAT_CLOTH, 8);
    addTube(out, P( 0.42f, 1.34f, 0), P( 0.53f, 0.98f, 0.12f), 0.115f, coat, MAT_CLOTH, 8);
    addEllipsoid(out, P(-0.52f, 0.96f, 0.12f), {0.105f, 0.13f, 0.11f}, navy, MAT_CLOTH);
    addEllipsoid(out, P( 0.53f, 0.96f, 0.12f), {0.105f, 0.13f, 0.11f}, navy, MAT_CLOTH);
    addTube(out, P(-0.47f, 1.17f, 0.08f), P(-0.55f, 1.08f, 0.12f), 0.024f, gold, MAT_GOLD, 6);
    addTube(out, P( 0.47f, 1.17f, 0.08f), P( 0.55f, 1.08f, 0.12f), 0.024f, gold, MAT_GOLD, 6);

    // Hood/cape panels flow behind the shoulders; small cloud emblems give the outfit its own identity.
    Vec3 capeA = P(-0.28f, 1.38f, -0.17f), capeB = P(0.28f, 1.38f, -0.17f);
    const float capeSway = std::sin(w.time * 3.2f) * 0.045f + w.playerVel.z * -0.006f;
    Vec3 capeC = P(0.44f, 0.42f + capeSway, -0.46f), capeD = P(-0.38f, 0.48f - capeSway, -0.46f);
    addMaterialQuad(out, capeA, capeB, capeC, capeD, {105, 164, 225, 255}, MAT_CLOTH);
    addTube(out, capeA, capeD, 0.018f, gold, MAT_GOLD, 6);
    addTube(out, capeB, capeC, 0.018f, gold, MAT_GOLD, 6);
    addCloudCluster(out, P(0, 1.07f, 0.265f), 0.10f, {232, 246, 255, 255});

    // Neck, face, expressive eyes, and layered swept hair.
    addTube(out, P(0, 1.42f, 0), P(0, 1.57f, 0), 0.13f, skin, MAT_NONE, 8);
    addEllipsoid(out, P(0, 1.77f, 0.035f), {0.255f, 0.31f, 0.225f}, skin, MAT_NONE, 9, 14);
    addEllipsoid(out, P(0, 2.00f, -0.015f), {0.275f, 0.17f, 0.235f}, hair, MAT_CLOTH, 7, 14);
    addEllipsoid(out, P(-0.17f, 1.90f, 0.08f), {0.12f, 0.18f, 0.18f}, hair, MAT_CLOTH);
    addEllipsoid(out, P( 0.15f, 1.94f, 0.11f), {0.13f, 0.18f, 0.17f}, hair, MAT_CLOTH);
    addEllipsoid(out, P(-0.095f, 1.79f, 0.242f), {0.045f, 0.025f, 0.018f}, {36, 83, 143, 255}, MAT_NONE);
    addEllipsoid(out, P( 0.095f, 1.79f, 0.242f), {0.045f, 0.025f, 0.018f}, {36, 83, 143, 255}, MAT_NONE);
    addTube(out, P(-0.13f, 1.84f, 0.235f), P(-0.055f, 1.84f, 0.245f), 0.014f, hair, MAT_NONE, 5);
    addTube(out, P(0.055f, 1.84f, 0.245f), P(0.13f, 1.84f, 0.235f), 0.014f, hair, MAT_NONE, 5);
    addEllipsoid(out, P(-0.11f, 1.80f, 0.258f), {0.012f, 0.016f, 0.009f}, {245, 250, 255, 255}, MAT_NONE, 4, 6);
    addEllipsoid(out, P( 0.08f, 1.80f, 0.258f), {0.012f, 0.016f, 0.009f}, {245, 250, 255, 255}, MAT_NONE, 4, 6);
    addTube(out, P(-0.04f, 1.68f, 0.25f), P(0.04f, 1.68f, 0.25f), 0.009f, {155, 88, 92, 255}, MAT_NONE, 5);
    for (int i = 0; i < 4; ++i) {
        float x = -0.18f + float(i) * 0.12f;
        addTube(out, P(x, 2.04f, 0.06f), P(x + 0.08f, 1.88f - 0.025f * (i % 2), 0.235f), 0.055f,
                (i == 1) ? Color4{68, 125, 178, 255} : hair, MAT_CLOTH, 6);
    }

    // The bespoke cloud-gold sword: navy grip, gold guard, ruby setting and a pale blue crystal blade.
    float swing = (w.swordTimer > 0.0f) ? std::sin((0.28f - w.swordTimer) / 0.28f * PI) * 0.50f : 0.0f;
    Vec3 hand = P(0.54f, 0.96f, 0.16f);
    Vec3 guard = P(0.68f + swing * 0.12f, 1.15f, 0.31f + swing * 0.10f);
    Vec3 tip = P(0.98f + swing * 0.58f, 1.92f + swing * 0.08f, 0.56f + swing * 0.55f);
    addTube(out, hand, guard, 0.055f, gold, MAT_GOLD, 7);
    // Dark-blue leather wraps sit over the gilded grip; the ruby is the sword's focal jewel.
    for (int i = 0; i < 3; ++i) {
        float y = 1.00f + i * 0.055f;
        addTube(out, P(0.57f, y, 0.20f), P(0.62f, y + 0.025f, 0.25f), 0.018f, navy, MAT_CLOTH, 5);
    }
    addTube(out, P(0.51f, 1.12f, 0.29f), P(0.82f, 1.20f, 0.29f), 0.045f, gold, MAT_GOLD, 8);
    addTube(out, P(0.51f, 1.12f, 0.29f), P(0.45f, 1.04f, 0.18f), 0.032f, gold, MAT_GOLD, 7);
    addTube(out, P(0.82f, 1.20f, 0.29f), P(0.88f, 1.28f, 0.39f), 0.032f, gold, MAT_GOLD, 7);
    addEllipsoid(out, P(0.67f, 1.16f, 0.34f), {0.078f, 0.078f, 0.048f}, {179, 38, 78, 255}, MAT_NONE, 7, 10);
    Vec3 bladeL0 = P(0.63f, 1.20f, 0.35f), bladeR0 = P(0.73f, 1.20f, 0.26f);
    Vec3 bladeL1 = P(0.78f, 1.55f, 0.49f), bladeR1 = P(0.91f, 1.55f, 0.41f);
    Vec3 bladePoint = tip;
    addMaterialTri(out, bladeL0, bladeR0, bladePoint, {184, 229, 255, 255}, MAT_PRISM, 0.0f, 0.0f, 1.0f, 0.0f, 0.5f, 1.0f);
    addMaterialTri(out, bladeR0, bladeR1, bladePoint, {223, 244, 255, 255}, MAT_PRISM, 0.0f, 0.0f, 0.4f, 0.5f, 0.5f, 1.0f);
    addMaterialTri(out, bladeR1, bladeL1, bladePoint, {173, 219, 255, 255}, MAT_PRISM, 0.4f, 0.5f, 0.0f, 0.5f, 0.5f, 1.0f);
    addMaterialTri(out, bladeL1, bladeL0, bladePoint, {205, 235, 255, 255}, MAT_PRISM, 0.0f, 0.5f, 0.0f, 0.0f, 0.5f, 1.0f);
    addTube(out, bladeL0, bladePoint, 0.018f, gold, MAT_GOLD, 5);
    addTube(out, bladeR0, bladePoint, 0.014f, {248, 251, 255, 255}, MAT_PRISM, 5);
    addTube(out, P(0.72f, 1.24f, 0.35f), P(0.72f, 1.33f, 0.37f), 0.035f, {255, 255, 255, 255}, MAT_PRISM, 5);

    // A soft blue energy wake follows the coat instead of square particles.
    for (int i = 0; i < 3; ++i) {
        Vec3 a = w.scarfTrail[i], b = w.scarfTrail[i + 1];
        addTube(out, a, b, 0.075f - i * 0.012f, {125, 207, 250, 230}, MAT_CLOTH, 7);
    }
}

void addCloudling(std::vector<Tri3D>& out, Vec3 p, float bob) {
    Vec3 c = p + Vec3{0, 0.48f + bob, 0};
    addEllipsoid(out, c, {0.48f, 0.38f, 0.43f}, {190, 222, 250, 255}, MAT_CLOTH, 7, 12);
    addEllipsoid(out, c + Vec3{-0.28f, 0.04f, -0.02f}, {0.28f, 0.26f, 0.30f}, {224, 241, 255, 255});
    addEllipsoid(out, c + Vec3{0.28f, 0.07f, 0.02f}, {0.25f, 0.29f, 0.30f}, {229, 244, 255, 255});
    addEllipsoid(out, c + Vec3{-0.13f, 0.02f, 0.395f}, {0.045f, 0.055f, 0.025f}, {35, 66, 105, 255});
    addEllipsoid(out, c + Vec3{0.13f, 0.02f, 0.395f}, {0.045f, 0.055f, 0.025f}, {35, 66, 105, 255});
    addEllipsoid(out, c + Vec3{0, -0.12f, 0.39f}, {0.055f, 0.025f, 0.02f}, {111, 145, 188, 255});
}

void addSkyGuardian(std::vector<Tri3D>& out, const GameWorld& w) {
    Color4 shell = (w.bossHurtFlash > 0) ? Color4{255, 177, 185, 255} : Color4{180, 209, 237, 255};
    Vec3 c = w.bossPos;
    addCloudCluster(out, c + Vec3{0, 1.35f, -0.1f}, 1.55f, {213, 236, 255, 255});
    addEllipsoid(out, c + Vec3{0, 0.90f, 0}, {1.25f, 1.18f, 1.05f}, shell, MAT_STONE, 9, 16);
    addEllipsoid(out, c + Vec3{0, 2.18f, 0.16f}, {0.78f, 0.72f, 0.70f}, {235, 244, 255, 255}, MAT_STONE, 8, 14);
    addEllipsoid(out, c + Vec3{0, 2.15f, 0.73f}, {0.52f, 0.36f, 0.16f}, {89, 142, 190, 255}, MAT_CLOTH, 7, 12);
    addEllipsoid(out, c + Vec3{-0.25f, 2.22f, 0.87f}, {0.06f, 0.05f, 0.035f}, {255, 218, 138, 255});
    addEllipsoid(out, c + Vec3{0.25f, 2.22f, 0.87f}, {0.06f, 0.05f, 0.035f}, {255, 218, 138, 255});
    addEllipsoid(out, c + Vec3{0, 1.10f, 1.00f}, {0.24f, 0.27f, 0.10f}, {160, 61, 104, 255}, MAT_NONE, 7, 10);
    addTube(out, c + Vec3{-0.66f, 2.55f, 0.0f}, c + Vec3{-1.02f, 3.08f, 0.10f}, 0.10f, {222, 184, 103, 255}, MAT_GOLD, 7);
    addTube(out, c + Vec3{0.66f, 2.55f, 0.0f}, c + Vec3{1.02f, 3.08f, 0.10f}, 0.10f, {222, 184, 103, 255}, MAT_GOLD, 7);
    addEllipsoid(out, c + Vec3{-0.8f, 0.45f, 0}, {0.36f, 0.42f, 0.36f}, shell, MAT_STONE);
    addEllipsoid(out, c + Vec3{0.8f, 0.45f, 0}, {0.36f, 0.42f, 0.36f}, shell, MAT_STONE);
}


struct InputState {
    float moveX = 0, moveY = 0;
    float camX = 0, camY = 0;
    bool jumpPressed = false, jumpHeld = false;
    bool dashPressed = false, slamPressed = false, hintPressed = false, attackPressed = false;
    bool prevJump = false, prevDash = false, prevSlam = false, prevHint = false, prevAttack = false;
};

void pollInputs(InputState& in, SDL_GameController* pad, bool& quit) {
    bool curJump = false, curDash = false, curSlam = false, curHint = false, curAttack = false;
    in.moveX = in.moveY = in.camX = in.camY = 0.0f;

    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) quit = true;
        if (e.type == SDL_FINGERDOWN) {
            if (e.tfinger.x > 0.5f) curHint = true;
            else curJump = true;
        }
    }

    const uint8_t* k = SDL_GetKeyboardState(nullptr);
    if (k[SDL_SCANCODE_ESCAPE]) quit = true;
    if (k[SDL_SCANCODE_A] || k[SDL_SCANCODE_LEFT])  in.moveX -= 1.0f;
    if (k[SDL_SCANCODE_D] || k[SDL_SCANCODE_RIGHT]) in.moveX += 1.0f;
    if (k[SDL_SCANCODE_W] || k[SDL_SCANCODE_UP])    in.moveY += 1.0f;
    if (k[SDL_SCANCODE_S] || k[SDL_SCANCODE_DOWN])  in.moveY -= 1.0f;
    if (k[SDL_SCANCODE_J]) in.camX -= 1.0f;
    if (k[SDL_SCANCODE_L]) in.camX += 1.0f;
    if (k[SDL_SCANCODE_SPACE] || k[SDL_SCANCODE_RETURN]) curJump = true;
    if (k[SDL_SCANCODE_LSHIFT] || k[SDL_SCANCODE_Z])     curDash = true;
    if (k[SDL_SCANCODE_E])                               curSlam = true;
    if (k[SDL_SCANCODE_C] || k[SDL_SCANCODE_F])          curAttack = true;
    if (k[SDL_SCANCODE_Q] || k[SDL_SCANCODE_H])          curHint = true;

    if (pad) {
        auto axis = [&](SDL_GameControllerAxis a) {
            float v = SDL_GameControllerGetAxis(pad, a) / 32767.0f;
            return (std::fabs(v) < 0.18f) ? 0.0f : v;
        };
        float lx = axis(SDL_CONTROLLER_AXIS_LEFTX);
        float ly = -axis(SDL_CONTROLLER_AXIS_LEFTY);
        float rx = axis(SDL_CONTROLLER_AXIS_RIGHTX);
        float ry = axis(SDL_CONTROLLER_AXIS_RIGHTY);
        if (std::fabs(lx) > 0.01f) in.moveX = lx;
        if (std::fabs(ly) > 0.01f) in.moveY = ly;
        in.camX += rx; in.camY += ry;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT))  in.moveX = -1;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) in.moveX =  1;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP))    in.moveY =  1;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN))  in.moveY = -1;

        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A)) curJump = true;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B)) curDash = true;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_X)) curAttack = true;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) ||
            SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) curSlam = true;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_Y)) curHint = true;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_START) &&
            SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_BACK)) quit = true;
    }

    in.jumpPressed = curJump && !in.prevJump;
    in.dashPressed = curDash && !in.prevDash;
    in.slamPressed = curSlam && !in.prevSlam;
    in.hintPressed = curHint && !in.prevHint;
    in.attackPressed = curAttack && !in.prevAttack;
    in.jumpHeld = curJump;
    in.prevJump = curJump; in.prevDash = curDash; in.prevSlam = curSlam; in.prevHint = curHint; in.prevAttack = curAttack;
}

void updateWorld(GameWorld& w, const InputState& in, float dt) {
    w.time += dt;
    if (w.hintTimer > 0) w.hintTimer -= dt;

    if (w.mode == GameMode::TITLE) {
        w.camYaw = w.time * 0.35f;
        if (in.jumpPressed) { w.mode = GameMode::CUTSCENE; w.cutStep = 0; playSfx(1); }
        return;
    }
    if (w.mode == GameMode::CUTSCENE) {
        if (in.jumpPressed) {
            w.cutStep++;
            playSfx(0);
            if (w.cutStep >= 4) w.mode = GameMode::PLAY;
        }
        return;
    }
    if (w.mode == GameMode::VICTORY) {
        w.camYaw += dt * 0.6f;
        if (in.jumpPressed) { w.resetWorld(); w.mode = GameMode::PLAY; }
        return;
    }

    // Moving platforms: carry the hero with the island while they are standing on it.
    for (auto& p : w.plats) {
        if (!p.moving) continue;
        const Vec3 oldPos = p.pos;
        p.pos.x = p.basePos.x + std::sin(w.time * p.speed) * p.ampX;
        p.pos.y = p.basePos.y + std::cos(w.time * p.speed) * p.ampY;
        const float oldTop = oldPos.y + p.half.y;
        const bool standingOn = w.grounded &&
            std::fabs(w.playerPos.y - oldTop) < 0.20f &&
            std::fabs(w.playerPos.x - oldPos.x) <= p.half.x + 0.35f &&
            std::fabs(w.playerPos.z - oldPos.z) <= p.half.z + 0.35f;
        if (standingOn) w.playerPos = w.playerPos + (p.pos - oldPos);
    }

    if (in.hintPressed) {
        static const char* HINTS[] = {
            "PIP: FIND GALE SPARKS TO UNLOCK A SECOND AIR-DASH!",
            "PIP: FIND CIRRUS CORES! HOLD JUMP IN THE AIR TO GLIDE!",
            "PIP: LOOK ABOVE THE GOLDEN SKY ARCH FOR THE SECRET MEDAL!",
            "PIP: THE SHRINE GUARDIAN WAKES AFTER ALL 8 SKY SHARDS!"
        };
        w.pipHint = HINTS[(int(w.time * 10) % 4)];
        w.hintTimer = 5.0f;
        playSfx(1);
    }

    if (w.swordTimer > 0.0f) w.swordTimer = std::max(0.0f, w.swordTimer - dt);
    if (w.swordCooldown > 0.0f) w.swordCooldown = std::max(0.0f, w.swordCooldown - dt);
    if (w.hurtTimer > 0.0f) w.hurtTimer = std::max(0.0f, w.hurtTimer - dt);
    if (in.attackPressed && w.swordCooldown <= 0.0f) {
        w.swordTimer = 0.28f;
        w.swordCooldown = 0.42f;
        w.bossHitThisSwing = false;
        playSfx(2);
    }

    // Camera orbit
    w.camYaw += in.camX * 2.3f * dt;
    w.camPitch = std::max(0.12f, std::min(0.85f, w.camPitch + in.camY * 1.4f * dt));

    // Player movement relative to camera
    Vec3 fwd{std::sin(w.camYaw), 0, std::cos(w.camYaw)};
    Vec3 right{std::cos(w.camYaw), 0, -std::sin(w.camYaw)};
    Vec3 wish = fwd * in.moveY + right * in.moveX;
    float wishLen = len3(wish);
    if (wishLen > 1.0f) wish = wish * (1.0f / wishLen);

    if (wishLen > 0.1f) {
        w.playerYaw = std::atan2(wish.x, wish.z);
    }

    float maxSpd = (w.power == PowerUp::GALE) ? 10.5f : 8.5f;
    if (w.dashTimer > 0) {
        w.dashTimer -= dt;
        maxSpd = 17.5f;
    } else {
        w.playerVel.x += (wish.x * maxSpd - w.playerVel.x) * std::min(1.0f, dt * 11.0f);
        w.playerVel.z += (wish.z * maxSpd - w.playerVel.z) * std::min(1.0f, dt * 11.0f);
    }

    // Dash / Kitsune Air-Dash
    if (in.dashPressed && (w.grounded || (w.power == PowerUp::GALE && w.airDashesLeft > 0))) {
        if (!w.grounded) { w.airDashesLeft--; w.playerVel.y = 4.5f; }
        Vec3 dir{std::sin(w.playerYaw), 0, std::cos(w.playerYaw)};
        w.playerVel.x = dir.x * 18.0f;
        w.playerVel.z = dir.z * 18.0f;
        w.dashTimer = 0.22f;
        playSfx(2);
    }

    // Ground slam
    if (in.slamPressed && !w.grounded) {
        w.playerVel.y = -24.0f;
        w.playerVel.x *= 0.25f;
        w.playerVel.z *= 0.25f;
        playSfx(2);
    }

    // Coyote jump + Crane glide
    if (w.grounded) { w.coyoteTimer = 0.14f; w.airDashesLeft = (w.power == PowerUp::GALE) ? 2 : 1; }
    else w.coyoteTimer -= dt;

    if (in.jumpPressed && w.coyoteTimer > 0) {
        w.playerVel.y = (w.dashTimer > 0) ? 13.5f : 12.2f; // Long Jump if dashing!
        w.grounded = false;
        w.coyoteTimer = 0;
        playSfx(0);
    }

    float grav = 28.0f;
    if (w.power == PowerUp::CIRRUS && !w.grounded && in.jumpHeld && w.playerVel.y < 0) {
        grav = 5.5f; // Smooth anime glider!
    }
    w.playerVel.y -= grav * dt;

    // Integrate & collide against platforms
    Vec3 prevPos = w.playerPos;
    w.playerPos = w.playerPos + w.playerVel * dt;
    w.grounded = false;

    for (const auto& p : w.plats) {
        float px = p.half.x + 0.45f, pz = p.half.z + 0.45f;
        if (std::fabs(w.playerPos.x - p.pos.x) <= px && std::fabs(w.playerPos.z - p.pos.z) <= pz) {
            float topY = p.pos.y + p.half.y;
            if (prevPos.y >= topY - 0.35f && w.playerPos.y <= topY + 0.05f && w.playerVel.y <= 0) {
                w.playerPos.y = topY;
                w.playerVel.y = 0;
                w.grounded = true;
            }
        }
    }

    // Respawn if fallen into the clouds
    if (w.playerPos.y < -14.0f) {
        w.hp--;
        playSfx(4);
        if (w.hp <= 0) w.resetWorld();
        else { w.playerPos = {0, 4.0f, 0}; w.playerVel = {0, 0, 0}; w.hurtTimer = 1.0f; }
    }

    // Scarf trail follow
    Vec3 anchor = w.playerPos + Vec3{0, 1.0f, 0};
    for (int i = 0; i < 4; ++i) {
        Vec3 target = (i == 0) ? anchor : w.scarfTrail[i - 1];
        Vec3 diff = w.scarfTrail[i] - target;
        float dist = len3(diff);
        if (dist > 0.32f) w.scarfTrail[i] = target + diff * (0.32f / dist);
        w.scarfTrail[i].y += std::sin(w.time * 8.0f + i) * 0.008f;
    }

    // Star Shards
    for (auto& s : w.items) {
        if (!s.collected && len3(w.playerPos + Vec3{0, 0.8f, 0} - s.pos) < 1.35f) {
            s.collected = true;
            w.shards++;
            playSfx(1);
            if (s.isMedal) { w.pipHint = "SECRET CHRONO MEDAL FOUND!"; w.hintTimer = 4.0f; }
        }
    }

    // Power-up orbs
    for (auto& o : w.orbs) {
        if (o.cooldown > 0) o.cooldown -= dt;
        else if (len3(w.playerPos + Vec3{0, 0.8f, 0} - o.pos) < 1.4f) {
            o.cooldown = 6.0f;
            w.power = static_cast<PowerUp>(o.type);
            w.pipHint = (o.type == 1) ? "GALE SPARK! PRESS B/SHIFT MID-AIR FOR A SECOND AIR-DASH!"
                                      : "CIRRUS VEIL! HOLD JUMP IN MID-AIR TO GLIDE!";
            w.hintTimer = 4.5f;
            playSfx(3);
        }
    }

    // Enemies
    for (auto& en : w.enemies) {
        if (!en.alive) continue;
        en.pos.x += en.dir * 2.2f * dt;
        if (std::fabs(en.pos.x - en.home.x) > 2.6f) en.dir *= -1.0f;
        Vec3 d = (w.playerPos + Vec3{0, 0.6f, 0}) - en.pos;
        Vec3 forward{std::sin(w.playerYaw), 0, std::cos(w.playerYaw)};
        float front = dot3(norm3(en.pos - w.playerPos), forward);
        if (w.swordTimer > 0.06f && w.swordTimer < 0.25f && len3(d) < 2.35f && front > -0.15f) {
            en.alive = false;
            playSfx(3);
        } else if (len3(d) < 1.3f && w.hurtTimer <= 0.0f) {
            if (w.playerVel.y < -1.0f || w.dashTimer > 0) {
                en.alive = false;
                w.playerVel.y = 10.5f;
                playSfx(2);
            } else {
                w.hp--;
                w.hurtTimer = 0.9f;
                w.playerVel.y = 7.0f;
                w.playerVel.x = -d.x * 6.0f;
                playSfx(4);
                if (w.hp <= 0) w.resetWorld();
            }
        }
    }

    // Cloud-forged shrine guardian: it wakes when the eight sky shards are recovered.
    if (w.bossHp > 0 && w.shards >= 8) {
        if (w.bossHurtFlash > 0) w.bossHurtFlash -= dt;
        float distToPlayer = len3(w.playerPos - w.bossPos);
        if (distToPlayer < 16.0f) {
            w.bossTimer += dt;
            Vec3 toP = w.playerPos - w.bossPos; toP.y = 0;
            if (len3(toP) > 0.5f) {
                Vec3 dir = norm3(toP);
                w.bossPos.x += dir.x * (2.6f + (3 - w.bossHp) * 0.9f) * dt;
                w.bossPos.z += dir.z * (2.6f + (3 - w.bossHp) * 0.9f) * dt;
            }
            if (w.bossTimer > 2.5f && w.bossPos.y <= 12.25f) {
                w.bossVelY = 11.5f;
                w.bossTimer = 0.0f;
            }
        }
        w.bossVelY -= 26.0f * dt;
        w.bossPos.y += w.bossVelY * dt;
        if (w.bossPos.y < 12.2f) { w.bossPos.y = 12.2f; w.bossVelY = 0; }

        Vec3 bd = (w.playerPos + Vec3{0, 0.5f, 0}) - (w.bossPos + Vec3{0, 1.0f, 0});
        if (w.swordTimer > 0.06f && w.swordTimer < 0.25f && !w.bossHitThisSwing && len3(bd) < 3.35f) {
            w.bossHp--;
            w.bossHurtFlash = 0.8f;
            w.bossHitThisSwing = true;
            playSfx(3);
            if (w.bossHp <= 0) { w.mode = GameMode::VICTORY; playSfx(3); }
        }
        if (len3(bd) < 2.2f && w.bossHurtFlash <= 0 && w.hurtTimer <= 0.0f) {
            if (w.playerPos.y > w.bossPos.y + 1.4f && w.playerVel.y < 0) {
                w.bossHp--;
                w.bossHurtFlash = 1.0f;
                w.playerVel.y = 13.0f;
                playSfx(2);
                if (w.bossHp <= 0) {
                    w.mode = GameMode::VICTORY;
                    playSfx(3);
                }
            } else {
                w.hp--;
                w.hurtTimer = 1.0f;
                w.playerVel.y = 8.0f;
                w.playerVel.z = -10.0f;
                playSfx(4);
                if (w.hp <= 0) w.resetWorld();
            }
        }
    }

    // Smooth third-person camera
    Vec3 targetCam = w.playerPos + Vec3{0, 1.8f, 0}
        - Vec3{std::sin(w.camYaw) * std::cos(w.camPitch), -std::sin(w.camPitch), std::cos(w.camYaw) * std::cos(w.camPitch)} * 9.5f;
    w.camPos = w.camPos + (targetCam - w.camPos) * std::min(1.0f, dt * 8.0f);
}


void loadMaterialTextures(SDL_Renderer* ren) {
#if defined(__WIIU__) || defined(__WUT__)
    const char* path = "/vol/content/textures/sky_atlas.bmp";
#else
    const char* path = "assets/textures/sky_atlas.bmp";
#endif
    SDL_Surface* source = SDL_LoadBMP(path);
    if (source) {
        SDL_Surface* rgba = SDL_ConvertSurfaceFormat(source, SDL_PIXELFORMAT_RGBA32, 0);
        SDL_FreeSurface(source);
        if (rgba) {
            gAtlasWidth = rgba->w;
            gAtlasHeight = rgba->h;
            gAtlasPixels.resize(size_t(gAtlasWidth) * size_t(gAtlasHeight) * 4u);
            for (int y = 0; y < gAtlasHeight; ++y) {
                const uint8_t* src = static_cast<const uint8_t*>(rgba->pixels) + y * rgba->pitch;
                std::memcpy(gAtlasPixels.data() + size_t(y) * size_t(gAtlasWidth) * 4u,
                            src, size_t(gAtlasWidth) * 4u);
            }
            SDL_FreeSurface(rgba);
        }
    }
    gFramePixels.resize(size_t(RASTER_W) * size_t(RASTER_H) * 4u);
    gDepthBuffer.resize(size_t(RASTER_W) * size_t(RASTER_H));
    gFrameTexture = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, RASTER_W, RASTER_H);
    if (gFrameTexture) SDL_SetTextureBlendMode(gFrameTexture, SDL_BLENDMODE_NONE);
}

void destroyMaterialTextures() {
    if (gFrameTexture) SDL_DestroyTexture(gFrameTexture);
    gFrameTexture = nullptr;
    gAtlasPixels.clear();
    gFramePixels.clear();
    gDepthBuffer.clear();
}

void rasterizeAndPresent(SDL_Renderer* ren, const std::vector<ScreenTri>& triangles) {
    if (!gFrameTexture || gFramePixels.empty()) return;
    // Clear to a soft vertical sky gradient; geometry is then depth-tested over it.
    for (int y = 0; y < RASTER_H; ++y) {
        float t = float(y) / float(RASTER_H - 1);
        uint8_t r = uint8_t(77.0f + 67.0f * t);
        uint8_t g = uint8_t(158.0f + 64.0f * t);
        uint8_t b = uint8_t(239.0f + 12.0f * t);
        for (int x = 0; x < RASTER_W; ++x) {
            size_t q = (size_t(y) * RASTER_W + x) * 4u;
            gFramePixels[q + 0] = r; gFramePixels[q + 1] = g;
            gFramePixels[q + 2] = b; gFramePixels[q + 3] = 255;
        }
    }
    std::fill(gDepthBuffer.begin(), gDepthBuffer.end(), std::numeric_limits<float>::infinity());

    for (const ScreenTri& t : triangles) {
        float minXf = std::min(t.x0, std::min(t.x1, t.x2));
        float maxXf = std::max(t.x0, std::max(t.x1, t.x2));
        float minYf = std::min(t.y0, std::min(t.y1, t.y2));
        float maxYf = std::max(t.y0, std::max(t.y1, t.y2));
        int minX = std::max(0, int(std::floor(minXf)));
        int maxX = std::min(RASTER_W - 1, int(std::ceil(maxXf)));
        int minY = std::max(0, int(std::floor(minYf)));
        int maxY = std::min(RASTER_H - 1, int(std::ceil(maxYf)));
        if (minX > maxX || minY > maxY) continue;
        float area = (t.x1 - t.x0) * (t.y2 - t.y0) - (t.y1 - t.y0) * (t.x2 - t.x0);
        if (std::fabs(area) < 0.0001f) continue;
        float invZ0 = 1.0f / std::max(0.001f, t.z0);
        float invZ1 = 1.0f / std::max(0.001f, t.z1);
        float invZ2 = 1.0f / std::max(0.001f, t.z2);
        for (int y = minY; y <= maxY; ++y) {
            float py = float(y) + 0.5f;
            for (int x = minX; x <= maxX; ++x) {
                float px = float(x) + 0.5f;
                float w0 = ((t.x1 - px) * (t.y2 - py) - (t.y1 - py) * (t.x2 - px)) / area;
                float w1 = ((t.x2 - px) * (t.y0 - py) - (t.y2 - py) * (t.x0 - px)) / area;
                float w2 = 1.0f - w0 - w1;
                if (w0 < -0.001f || w1 < -0.001f || w2 < -0.001f) continue;
                float iz = w0 * invZ0 + w1 * invZ1 + w2 * invZ2;
                if (iz <= 0.000001f) continue;
                float depth = 1.0f / iz;
                size_t pixelIndex = size_t(y) * RASTER_W + size_t(x);
                if (depth >= gDepthBuffer[pixelIndex]) continue;

                float u = (w0 * t.u0 * invZ0 + w1 * t.u1 * invZ1 + w2 * t.u2 * invZ2) / iz;
                float v = (w0 * t.v0 * invZ0 + w1 * t.v1 * invZ1 + w2 * t.v2 * invZ2) / iz;
                uint8_t tr = 255, tg = 255, tb = 255, ta = 255;
                if (t.material >= 0 && !gAtlasPixels.empty() && gAtlasWidth > 0 && gAtlasHeight > 0) {
                    int tx = std::max(0, std::min(gAtlasWidth - 1, int(u * gAtlasWidth)));
                    int ty = std::max(0, std::min(gAtlasHeight - 1, int(v * gAtlasHeight)));
                    size_t ti = (size_t(ty) * gAtlasWidth + size_t(tx)) * 4u;
                    tr = gAtlasPixels[ti]; tg = gAtlasPixels[ti + 1];
                    tb = gAtlasPixels[ti + 2]; ta = gAtlasPixels[ti + 3];
                }
                uint8_t sr = uint8_t((unsigned(tr) * t.col.r) / 255u);
                uint8_t sg = uint8_t((unsigned(tg) * t.col.g) / 255u);
                uint8_t sb = uint8_t((unsigned(tb) * t.col.b) / 255u);
                unsigned alpha = (unsigned(ta) * t.col.a) / 255u;
                size_t q = pixelIndex * 4u;
                if (alpha < 255u) {
                    unsigned inv = 255u - alpha;
                    sr = uint8_t((unsigned(sr) * alpha + unsigned(gFramePixels[q]) * inv) / 255u);
                    sg = uint8_t((unsigned(sg) * alpha + unsigned(gFramePixels[q + 1]) * inv) / 255u);
                    sb = uint8_t((unsigned(sb) * alpha + unsigned(gFramePixels[q + 2]) * inv) / 255u);
                }
                gFramePixels[q] = sr; gFramePixels[q + 1] = sg; gFramePixels[q + 2] = sb; gFramePixels[q + 3] = 255;
                gDepthBuffer[pixelIndex] = depth;
            }
        }
    }
    SDL_UpdateTexture(gFrameTexture, nullptr, gFramePixels.data(), RASTER_W * 4);
    SDL_RenderCopy(ren, gFrameTexture, nullptr, nullptr);
}

void renderWorld(SDL_Renderer* ren, const GameWorld& w) {
    static std::vector<Tri3D> tris;
    tris.clear();
    if (tris.capacity() < 18000) tris.reserve(18000);

    // Layered cloud banks and distant floating landforms create scale around the playable route.
    for (int i = 0; i < 4; ++i) {
        float z = -12.0f + i * 26.0f;
        float x = (i % 2 == 0) ? -17.0f : 18.0f;
        addCloudCluster(tris, {x, -1.5f + 0.35f * std::sin(w.time * 0.2f + i), z}, 4.1f,
                        {219, 239, 255, 255});
        addCloudCluster(tris, {-x * 0.72f, 5.0f + 0.25f * std::cos(w.time * 0.18f + i), z + 7.0f}, 2.7f,
                        {237, 247, 255, 255});
    }
    // Small distant isles are scenery only; collision is reserved for the route platforms.
    for (int i = 0; i < 5; ++i) {
        float z = 8.0f + i * 17.0f;
        float x = (i % 2 ? -1.0f : 1.0f) * (15.0f + (i % 3) * 2.5f);
        Platform distant{{x, 6.0f + (i % 2) * 4.0f, z}, {2.1f, 0.35f, 2.0f},
                         {148, 205, 203, 255}, {113, 149, 174, 255}};
        addFloatingIsland(tris, distant, 0.25f);
        addCloudCluster(tris, {x, 3.5f + (i % 2) * 4.0f, z}, 1.4f, {223, 240, 255, 255});
    }

    // Main route: each platform is a beveled floating island with stone strata and soft cloud undercut.
    for (const auto& p : w.plats) {
        if (p.half.y > std::max(p.half.x, p.half.z) * 1.4f || (p.half.x > 3.0f && p.half.z < 1.0f)) {
            addBox(tris, p.pos, p.half, p.top, p.side); // shrine pillars and crossbeam
        } else if (p.half.x < 2.0f && p.half.z < 2.0f && p.half.y > 0.9f) {
            addEllipsoid(tris, p.pos, p.half, p.top, MAT_GRASS, 8, 14); // mist-tree canopy
        } else {
            addFloatingIsland(tris, p, 1.0f);
        }
    }

    // Sky shards and the secret medal are faceted crystals with a subtle orbiting glint.
    for (const auto& shard : w.items) {
        if (shard.collected) continue;
        Color4 c = shard.isMedal ? Color4{255, 202, 132, 255} : Color4{139, 224, 255, 255};
        Vec3 p = shard.pos + Vec3{0, std::sin(w.time * 3.8f + shard.pos.z) * 0.20f, 0};
        addDiamond(tris, p, shard.isMedal ? 0.58f : 0.40f, shard.isMedal ? 0.82f : 0.60f,
                   w.time * 1.8f, c);
        addEllipsoid(tris, p, {0.12f, 0.12f, 0.12f}, {238, 250, 255, 255}, MAT_PRISM, 5, 8, true);
    }

    // Two distinct cloud-themed power-up relics, each built as a little floating shrine.
    for (const auto& orb : w.orbs) {
        if (orb.cooldown > 0) continue;
        Color4 c = (orb.type == 1) ? Color4{82, 211, 255, 255} : Color4{221, 241, 255, 255};
        Vec3 p = orb.pos + Vec3{0, std::sin(w.time * 2.6f + orb.pos.x) * 0.18f, 0};
        addCloudCluster(tris, p + Vec3{0, -0.22f, 0}, 0.58f, {219, 241, 255, 255});
        addDiamond(tris, p, 0.55f, 0.68f, -w.time * 1.3f, c);
        addEllipsoid(tris, p, {0.16f, 0.16f, 0.16f}, {255, 255, 255, 255}, MAT_PRISM, 6, 10, true);
        for (int j = 0; j < 3; ++j) {
            float a = w.time * 1.5f + j * 2.094f;
            addEllipsoid(tris, p + Vec3{std::cos(a) * 0.72f, std::sin(a * 1.4f) * 0.13f, std::sin(a) * 0.72f},
                         {0.065f, 0.065f, 0.065f}, {250, 253, 255, 255}, MAT_PRISM, 4, 7, true);
        }
    }

    // Friendly-looking cloudlings replace the old square enemies.
    for (const auto& enemy : w.enemies) {
        if (!enemy.alive) continue;
        float hop = std::fabs(std::sin(w.time * 4.6f + enemy.bob)) * 0.22f;
        addCloudling(tris, enemy.pos, hop);
    }

    // Cloud-forged guardian stays asleep until the eight main shards are found.
    if (w.bossHp > 0 && w.shards >= 8) addSkyGuardian(tris, w);

    // Fully articulated stylised hero with layered cloth, face, hair, piping and the ruby sword.
    addHeroModel(tris, w);

    // Pip, the tiny orbiting cloud-sprite companion.
    Vec3 pipPos = w.playerPos + Vec3{std::cos(w.time * 2.8f) * 0.90f,
                                     2.05f + std::sin(w.time * 3.6f) * 0.14f,
                                     std::sin(w.time * 2.8f) * 0.90f};
    addCloudCluster(tris, pipPos, 0.20f, {235, 248, 255, 255});
    addEllipsoid(tris, pipPos + Vec3{0, 0.02f, 0.13f}, {0.09f, 0.09f, 0.07f},
                 {255, 225, 142, 255}, MAT_GOLD, 5, 8, true);

    // Camera basis
    Vec3 lookTarget = (w.mode == GameMode::TITLE) ? Vec3{0, 2, 10} : (w.playerPos + Vec3{0, 1.3f, 0});
    Vec3 camPos = (w.mode == GameMode::TITLE)
        ? Vec3{std::sin(w.camYaw) * 18.0f, 10.0f, 10.0f - std::cos(w.camYaw) * 18.0f}
        : w.camPos;

    Vec3 cz = norm3(lookTarget - camPos);
    Vec3 cx = norm3(cross3({0, 1, 0}, cz));
    Vec3 cy = cross3(cz, cx);

    auto toCam = [&](const Vec3& p) -> Vec3 {
        Vec3 d = p - camPos;
        return {dot3(d, cx), dot3(d, cy), dot3(d, cz)};
    };

    const Vec3 sunDir = norm3({0.45f, 0.85f, -0.35f});
    static std::vector<ScreenTri> screenTris;
    screenTris.clear();
    if (screenTris.capacity() < tris.size()) screenTris.reserve(tris.size());
    constexpr float fov = 760.0f;

    for (const auto& t : tris) {
        Vec3 c0 = toCam(t.v0), c1 = toCam(t.v1), c2 = toCam(t.v2);
        if (c0.z < 0.35f || c1.z < 0.35f || c2.z < 0.35f) continue;

        Vec3 n = cross3(t.v1 - t.v0, t.v2 - t.v0);
        if (dot3(n, t.v0 - camPos) >= 0.0f) continue; // Backface cull

        Vec3 wn = norm3(n);
        float shade = t.unlit ? 1.0f : (dot3(wn, sunDir) > 0.2f ? 1.0f : (dot3(wn, sunDir) > -0.25f ? 0.82f : 0.66f));
        Color4 col{uint8_t(t.col.r * shade), uint8_t(t.col.g * shade), uint8_t(t.col.b * shade), 255};

        float sx0 = RASTER_W * 0.5f + (c0.x / c0.z) * fov * 0.5f;
        float sy0 = RASTER_H * 0.5f - (c0.y / c0.z) * fov * 0.5f;
        float sx1 = RASTER_W * 0.5f + (c1.x / c1.z) * fov * 0.5f;
        float sy1 = RASTER_H * 0.5f - (c1.y / c1.z) * fov * 0.5f;
        float sx2 = RASTER_W * 0.5f + (c2.x / c2.z) * fov * 0.5f;
        float sy2 = RASTER_H * 0.5f - (c2.y / c2.z) * fov * 0.5f;
        float avgZ = (c0.z + c1.z + c2.z) * (1.0f / 3.0f);
        const bool textured = (t.material >= 0 && t.material < MAT_COUNT);
        int tile = textured ? t.material : 0;
        float tileX = float(tile % 3), tileY = float(tile / 3);
        auto atlasU = [&](float u) { return (tileX * 128.0f + 1.0f + 126.0f * u) / 384.0f; };
        auto atlasV = [&](float v) { return (tileY * 128.0f + 1.0f + 126.0f * v) / 256.0f; };
        screenTris.push_back({sx0, sy0, sx1, sy1, sx2, sy2, avgZ, col,
                              atlasU(t.u0), atlasV(t.v0t), atlasU(t.u1), atlasV(t.v1t),
                              atlasU(t.u2), atlasV(t.v2t), t.material, c0.z, c1.z, c2.z});
    }

    rasterizeAndPresent(ren, screenTris);

    // HUD & Story Overlays
    if (w.mode == GameMode::TITLE) {
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ren, 15, 20, 45, 175);
        SDL_Rect box{180, 180, 920, 320};
        SDL_RenderFillRect(ren, &box);
        drawText(ren, 235, 225, 6, {255, 225, 95, 255}, "ASTRALIS: SHATTERED SKIES");
        drawText(ren, 310, 305, 3, {135, 225, 255, 255}, "WORLD 1 - THE CLOUDGARDEN ISLES");
        drawText(ren, 355, 395, 3, {255, 255, 255, 255}, "PRESS A / SPACE TO BEGIN");
    } else if (w.mode == GameMode::CUTSCENE) {
        static const char* LINES[4] = {
            "KUROGANE: THE SKY WILL BE MINE TO REMAKE.",
            "PIP: WHOA! THAT PRISM SHARD JUST FUSED WITH YOUR SCARF!",
            "RENJI: THE CLOUD ISLES ARE FALLING QUIET. WE HAVE TO REACH THE SHRINE!",
            "PIP: READY? LET'S RESTORE THE HEART OF THE CLOUDGARDEN!"
        };
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ren, 15, 18, 38, 220);
        SDL_Rect box{70, 500, 1140, 170};
        SDL_RenderFillRect(ren, &box);
        drawText(ren, 100, 535, 3, {255, 235, 120, 255}, LINES[w.cutStep]);
        drawText(ren, 820, 625, 2, {180, 220, 255, 255}, "PRESS A / SPACE TO CONTINUE");
    } else {
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ren, 15, 20, 40, 175);
        SDL_Rect topBar{20, 16, 610, 46};
        SDL_RenderFillRect(ren, &topBar);
        std::string hud = "HEARTS:" + std::to_string(w.hp) + "  SKY SHARDS:" + std::to_string(w.shards) + "/8";
        drawText(ren, 36, 28, 3, {225, 245, 255, 255}, hud);
        std::string powerLabel = (w.power == PowerUp::GALE) ? "GALE SPARK" : ((w.power == PowerUp::CIRRUS) ? "CIRRUS VEIL" : "CLOUDWALKER");
        drawText(ren, 36, 53, 2, {255, 225, 157, 255}, powerLabel);
        if (w.shards >= 8 && w.bossHp > 0) {
            drawText(ren, 870, 30, 2, {255, 228, 177, 255}, "SHRINE GUARDIAN: " + std::to_string(w.bossHp));
        }

        if (w.hintTimer > 0) {
            SDL_Rect hbox{40, 642, 1200, 56};
            SDL_SetRenderDrawColor(ren, 20, 45, 82, 205);
            SDL_RenderFillRect(ren, &hbox);
            drawText(ren, 62, 658, 2, {205, 235, 255, 255}, w.pipHint);
        }
        SDL_SetRenderDrawColor(ren, 18, 42, 76, 170);
        SDL_Rect controls{850, 16, 410, 46};
        SDL_RenderFillRect(ren, &controls);
        drawText(ren, 866, 26, 2, {215, 237, 255, 255}, "MOVE: STICK  JUMP: A  DASH: B  SLASH: X");
        if (w.mode == GameMode::VICTORY) {
            SDL_Rect vbox{220, 220, 840, 230};
            SDL_RenderFillRect(ren, &vbox);
            drawText(ren, 290, 265, 5, {255, 230, 150, 255}, "HARMONIC PRISM RESTORED!");
            drawText(ren, 360, 345, 3, {255, 255, 255, 255}, "PRESS A / SPACE TO PLAY AGAIN");
        }
    }
}

} // namespace

int main(int, char**) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) return 1;

    Uint32 windowFlags = SDL_WINDOW_SHOWN;
#if defined(__WIIU__) || defined(__WUT__)
    windowFlags |= SDL_WINDOW_FULLSCREEN;
#endif
    SDL_Window* win = SDL_CreateWindow("Astralis: Shattered Skies",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SCREEN_W, SCREEN_H, windowFlags);
    if (!win) { SDL_Quit(); return 2; }
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { SDL_DestroyWindow(win); SDL_Quit(); return 3; }
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    loadMaterialTextures(ren);

    SDL_AudioSpec want{};
    want.freq = 44100; want.format = AUDIO_S16SYS; want.channels = 1;
    want.samples = 1024; want.callback = audioCallback;
    SDL_AudioDeviceID adev = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
    if (adev) SDL_PauseAudioDevice(adev, 0);

    SDL_GameController* pad = nullptr;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) { pad = SDL_GameControllerOpen(i); break; }
    }

    GameWorld world;
    world.resetWorld();

    uint64_t last = SDL_GetPerformanceCounter();
    const double freq = double(SDL_GetPerformanceFrequency());
    bool quit = false;
    InputState in{}; // Keep edge-trigger history between frames; never recreate this inside the loop.

    while (!quit) {
        uint64_t now = SDL_GetPerformanceCounter();
        float dt = float(double(now - last) / freq);
        last = now;
        if (dt > 0.05f) dt = 0.05f;

        pollInputs(in, pad, quit);
        updateWorld(world, in, dt);
        renderWorld(ren, world);
        SDL_RenderPresent(ren);
    }

    if (pad) SDL_GameControllerClose(pad);
    if (adev) SDL_CloseAudioDevice(adev);
    destroyMaterialTextures();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}