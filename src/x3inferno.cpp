// x3Inferno: a crashed aircraft leaves a wreck that burns and smokes for minutes, where the
// game shows a two-second fireball and nothing after it. A standalone DLL for the mods folder, build
// 1.0.2.1, with no script extender; menu.cpp is its own in-game menu.
//
// Every explosion of the game is queued by one title function. This mod detours it, and when the
// explosion is a plane's or a helicopter's, its tick starts looped particle effects of the game's
// own at that place: a fire, a still smoke, and smoke emitters that climb again and again (the
// engine smokes only draw while their emitter moves), all scaled down over the wreck's time.
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <intrin.h>
#include <iterator>
#include <string>

#include "native_hook.hpp"
#include "x3inferno.hpp"

namespace {

// scripts/check-addresses.py checks every Native and Site below against the executable on disk.
struct Native {
    const char* name;
    std::uint32_t rva;  // its handler
    std::uint64_t hash; // which the handler carries in its code
};
struct Site {
    const char* name;
    std::uint32_t rva;
    std::size_t stolen; // whole instructions at its start
    std::uint64_t hash; // FNV-1a 64 of those bytes
};

// The explosion manager's "add": (arguments, bool, int). Every explosion passes here, the script
// native FIRE::ADD_EXPLOSION included, on whichever thread asked.
constexpr Site kAddExplosion = Site {"add explosion", 0x01C581A0, 5, 0x32e7a4b43d7f319cULL}; // push r15; push r14; push rsi
// Its arguments, as far as this needs them (read from the native's own code).
constexpr std::size_t kTag = 0x00;       // i32: the kind of explosion
constexpr std::size_t kPlace = 0x10;     // three floats
constexpr std::size_t kInvisible = 0x55; // u8: no effect is drawn
constexpr std::int32_t kPlaneTag = 6, kHeliTag = 56; // EXP_TAG_PLANE, EXP_TAG_HELI

constexpr Native n_use_asset{"GRAPHICS::USE_PARTICLE_FX_ASSET", 0x03C18490, 0x3DCB22ED5EF24F80ULL};
constexpr Native n_start_looped{"GRAPHICS::_START_PTFX_LOOPED_AT_COORD", 0x03C16E50, 0x98DF1D7AC33CD18CULL};
constexpr Native n_stop_looped{"GRAPHICS::STOP_PARTICLE_FX_LOOPED", 0x03C17540, 0xF774ECC4DD68F0C5ULL};
constexpr Native n_scale{"GRAPHICS::SET_PARTICLE_FX_LOOPED_SCALE", 0x03C182B0, 0x672F6C48E561E3F2ULL};
constexpr Native n_move{"GRAPHICS::SET_PARTICLE_FX_LOOPED_OFFSETS", 0x03C18240, 0x36B017C42C5B56A0ULL};
constexpr Native n_far{"GRAPHICS::SET_PARTICLE_FX_LOOPED_FAR_CLIP_DIST", 0x03C18180, 0x25F5285564FB2B8EULL};
constexpr Native n_add_explosion{"FIRE::ADD_EXPLOSION", 0x03C04930, 0x6256DACF8290A709ULL};
constexpr Native n_player_ped{"PLAYER::PLAYER_PED_ID", 0x04504480, 0x6471F11FF69D8A77ULL};
constexpr Native n_ground{"MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", 0x03E85910, 0x9CE61954D5D63565ULL};
constexpr Native n_coords{"ENTITY::GET_ENTITY_COORDS", 0x03C09D00, 0x6C660BB25792A0F9ULL};

constexpr std::uint32_t joaat(const char* text)
{
    std::uint32_t h = 0;
    for (; *text; ++text) {
        h += static_cast<std::uint8_t>(*text);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}
constexpr std::uint32_t kCore = joaat("core"); // the particle asset that is always loaded
static_assert(kCore == 0xC27BFEA1);

// The effects, all looped ones of "core" that Kerosene saw start (its research/sandbox/NOTES.md).
// Sizes are at "size = 100" and were not yet tuned in the game.
struct Effect {
    const char* name;
    float scale;
    float east, north, up; // metres from the wreck's place, at size 100
    bool fire;    // dies down over the second half; smoke streams stop one by one over the last quarter
    bool climbs;  // its emitter is moved up the column: the engine smokes barely draw standing still
};
constexpr Effect kEffects[] = {
    // An airliner is 40 m long and its fuel runs: the fire is a line of large ones 48 m long, and the
    // smoke a black column from along it (the user's pictures of real crashes, 2026-12-20).
    {"veh_engine_fire_wrecked_plume", 10.0f, 0, 0, 0, true, false},
    {"veh_engine_fire_wrecked_plume", 8.0f, 14, 0, 0, true, false},
    {"veh_engine_fire_wrecked_plume", 8.0f, -14, 0, 0, true, false},
    {"ent_amb_fire_bonfire", 12.0f, 0, 0, 0, true, false},
    {"ent_amb_fire_bonfire", 9.0f, 8, 3, 0, true, false},
    {"ent_amb_fire_bonfire", 9.0f, -8, -3, 0, true, false},
    {"ent_amb_fire_bonfire", 8.0f, 16, -2, 0, true, false},
    {"ent_amb_fire_bonfire", 8.0f, -16, 2, 0, true, false},
    {"ent_amb_fire_bonfire", 6.0f, 24, 1, 0, true, false},
    {"ent_amb_fire_bonfire", 6.0f, -24, -1, 0, true, false},
    {"ent_amb_fire_bonfire", 7.0f, 2, 9, 0, true, false},
    {"ent_amb_fire_bonfire", 7.0f, -2, -9, 0, true, false},
    {"ent_amb_smoke_factory_generic", 14.0f, 0, 0, 2, false, false},
    {"ent_amb_smoke_factory_generic", 11.0f, 14, 0, 2, false, false},
    {"ent_amb_smoke_factory_generic", 11.0f, -14, 0, 2, false, false},
    {"veh_exhaust_industrial_stack", 8.0f, 0, 0, 0, false, false},
    {"veh_engine_smoke_plane", 28.0f, 0, 0, 0, false, true},
    {"veh_engine_smoke_plane", 24.0f, 10, 0, 0, false, true},
    {"veh_engine_smoke_plane", 24.0f, -10, 0, 0, false, true},
    {"veh_engine_smoke_plane", 28.0f, 0, 4, 0, false, true},
    {"veh_engine_smoke_plane", 24.0f, 18, 0, 0, false, true},
    {"veh_engine_smoke_plane", 24.0f, -18, 0, 0, false, true},
    {"veh_engine_smoke_plane", 28.0f, 0, -4, 0, false, true},
    {"veh_engine_smoke_plane", 24.0f, 6, 0, 0, false, true},
    {"veh_engine_smoke_plane", 24.0f, -6, 0, 0, false, true},
    {"veh_engine_smoke_plane", 28.0f, 0, 0, 0, false, true},
    {"veh_engine_smoke_plane", 24.0f, 12, 3, 0, false, true},
    {"veh_engine_smoke_plane", 24.0f, -12, -3, 0, false, true},
    // The user: five times the smoke. A second effect, as one effect draws badly past a dozen emitters.
    {"veh_engine_smoke_plane_jet", 28.0f, 0, 6, 0, false, true},
    {"veh_engine_smoke_plane_jet", 24.0f, 22, 4, 0, false, true},
    {"veh_engine_smoke_plane_jet", 24.0f, -22, -4, 0, false, true},
    {"veh_engine_smoke_plane_jet", 28.0f, 4, -8, 0, false, true},
    {"veh_engine_smoke_plane_jet", 24.0f, 26, -3, 0, false, true},
    {"veh_engine_smoke_plane_jet", 24.0f, -26, 3, 0, false, true},
    {"veh_engine_smoke_plane_jet", 28.0f, -4, 10, 0, false, true},
    {"veh_engine_smoke_plane_jet", 24.0f, 15, 7, 0, false, true},
    {"veh_engine_smoke_plane_jet", 24.0f, -15, -7, 0, false, true},
    {"veh_engine_smoke_plane_jet", 28.0f, 8, -2, 0, false, true},
    {"veh_engine_smoke_plane_jet", 24.0f, 20, -8, 0, false, true},
    {"veh_engine_smoke_plane_jet", 24.0f, -20, 8, 0, false, true},
};
constexpr int kEffectCount = static_cast<int>(std::size(kEffects));
constexpr int kClimbers = 24;             // the effects above that climb (one smoke draws badly past about a dozen emitters)
constexpr float kColumn = 260.0f;         // metres a climbing emitter rises, at size 100
constexpr std::uint64_t kClimbMs = 20000; // in this long, then it starts again at the wreck
constexpr float kLean = 0.5f;             // the column leans this much of its height, to the east
constexpr float kSameWreck = 30.0f;       // an explosion this near a burning wreck is the same wreck
constexpr float kFallen = 40.0f;          // an explosion higher above the ground than this leaves no fire: the wreck lands elsewhere

struct Point {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

std::wstring g_ini;
std::uintptr_t g_base = 0;
std::FILE* g_log = nullptr;

void log(const char* format, ...)
{
    if (!g_log)
        return;
    va_list args;
    va_start(args, format);
    std::vfprintf(g_log, format, args);
    va_end(args);
    std::fputc('\n', g_log);
    std::fflush(g_log);
}

// Settings, read on the tick only. Reading the file is slow, so each is read again twice a second.
int setting(const wchar_t* name, int otherwise, int least, int most)
{
    struct Kept {
        const wchar_t* name; // a string literal: kept by its address
        int value;
        std::uint64_t read;
    };
    static Kept kept[12];
    static int count = 0;
    Kept* k = std::find_if(kept, kept + count, [&](const Kept& e) { return e.name == name; });
    if (k == kept + count) {
        if (count == static_cast<int>(std::size(kept)))
            return otherwise;
        *k = {name, 0, 0};
        ++count;
    }
    if (const std::uint64_t now = GetTickCount64(); !k->read || now - k->read >= 500) {
        k->read = now ? now : 1;
        k->value = static_cast<int>(GetPrivateProfileIntW(L"x3inferno", name, otherwise, g_ini.c_str()));
    }
    return std::clamp(k->value, least, most);
}

// --- the explosions the game makes ---

struct Explosion {
    std::int32_t tag;
    Point at;
    bool invisible;
    std::uint64_t refs[3]; // +0x20, +0x28, +0x30: entities, which is which not yet known
};
SRWLOCK g_seen_lock = SRWLOCK_INIT;
Explosion g_seen[16];
int g_seen_count = 0;

using AddExplosion = std::uint64_t (*)(const std::uint8_t*, std::uint64_t, std::uint64_t, std::uint64_t);
AddExplosion g_add_explosion = nullptr;

// On whichever thread asked for the explosion: only note it, the tick does the rest.
std::uint64_t add_explosion(const std::uint8_t* args, std::uint64_t b, std::uint64_t c, std::uint64_t d)
{
    while (!g_add_explosion) // called between the patch and the store of what it returned
        _mm_pause();
    Explosion e{};
    std::memcpy(&e.tag, args + kTag, 4);
    std::memcpy(&e.at, args + kPlace, 12);
    e.invisible = args[kInvisible] != 0;
    std::memcpy(e.refs, args + 0x20, sizeof e.refs);
    AcquireSRWLockExclusive(&g_seen_lock);
    if (g_seen_count < static_cast<int>(std::size(g_seen)))
        g_seen[g_seen_count++] = e;
    ReleaseSRWLockExclusive(&g_seen_lock);
    return g_add_explosion(args, b, c, d);
}

// --- natives, on the tick only ---

// What a handler gets in rcx: where its argument cells are, where its result goes, how many cells.
struct Frame {
    std::uint64_t* args;
    std::uint64_t* returns;
    std::int32_t count;
    std::int32_t reserved;
};

std::atomic<bool> g_dead{false}; // a native faulted: nothing more is called

// False when the handler faulted. It may then still hold the natives' lock, which would stop every
// script: the lock's first qword has its owner's thread id in the high half and the depth is at +16.
bool guarded(std::uintptr_t handler, Frame* frame)
{
    auto* lock = reinterpret_cast<std::uint32_t*>(g_base + native_hook::kNativeLockRva);
    const bool held = lock[1] == GetCurrentThreadId();
    const std::uint32_t depth = held ? lock[4] : 0;
    __try {
        reinterpret_cast<void (*)(Frame*)>(handler)(frame);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        for (int i = 0; i < 16 && lock[1] == GetCurrentThreadId() && lock[4] > depth; ++i)
            reinterpret_cast<void (*)(void*)>(g_base + native_hook::kLockLeaveRva)(lock);
        return false;
    }
}

// Handlers store vectors with aligned AVX moves, hence the alignment.
struct Call {
    alignas(32) std::uint64_t args[16] = {};
    alignas(32) std::uint64_t returns[16] = {};
    int count = 0;
    Call& u64(std::uint64_t v) { args[count++] = v; return *this; }
    Call& i32(std::int32_t v) { return u64(static_cast<std::uint32_t>(v)); }
    Call& f32(float v) { return u64(std::bit_cast<std::uint32_t>(v)); }
    Call& point(Point p) // a vector is two cells: x and y, then z
    {
        u64(std::bit_cast<std::uint32_t>(p.x) | static_cast<std::uint64_t>(std::bit_cast<std::uint32_t>(p.y)) << 32);
        return u64(std::bit_cast<std::uint32_t>(p.z));
    }
    bool run(const Native& native)
    {
        if (g_dead)
            return false;
        Frame frame{args, returns, count, 0};
        if (guarded(g_base + native.rva, &frame))
            return true;
        g_dead = true;
        log("%s faulted: x3Inferno is off until the game restarts", native.name);
        return false;
    }
};

// A looped effect of "core" at a place; 0 when the game did not start it.
int start_effect(const char* name, Point at, float scale)
{
    if (!Call().i32(static_cast<std::int32_t>(kCore)).run(n_use_asset))
        return 0;
    Call c;
    c.i32(static_cast<std::int32_t>(joaat(name))).point(at).point({}).f32(scale).i32(0).i32(0).i32(0).i32(0).i32(0);
    if (!c.run(n_start_looped) || !c.returns[0])
        return 0;
    const auto handle = static_cast<std::int32_t>(c.returns[0]);
    Call().i32(handle).f32(4000.0f).run(n_far); // metres: the game stops drawing an effect long before a crash is out of sight
    return handle;
}

// The ground under a place (probed from just above it, so a roof overhead is not taken); false when there is none.
bool ground_under(Point at, float& z)
{
    alignas(16) float found[4] = {}, normal[4] = {};
    Call c;
    c.point({at.x, at.y, at.z + 1.0f}).u64(reinterpret_cast<std::uint64_t>(found)).u64(reinterpret_cast<std::uint64_t>(normal));
    if (!c.run(n_ground) || !(c.returns[0] & 0xFF) || !std::isfinite(found[0]))
        return false;
    z = found[0];
    return true;
}

// --- the wrecks ---

struct Wreck {
    bool burning = false;
    Point at;
    std::uint64_t began = 0, scaled = 0;
    int effects[kEffectCount] = {};
};
Wreck g_wrecks[4];

void put_out(Wreck& w)
{
    for (int& handle : w.effects)
        if (handle) {
            Call().i32(handle).i32(0).run(n_stop_looped);
            handle = 0;
        }
    w.burning = false;
}

void set_alight(Point at, std::uint64_t now, float size)
{
    Wreck* w = nullptr;
    for (Wreck& other : g_wrecks) {
        if (other.burning && std::hypot(other.at.x - at.x, other.at.y - at.y, other.at.z - at.z) < kSameWreck)
            return;
        if (!w || (w->burning && (!other.burning || other.began < w->began)))
            w = &other; // a free one, or else the one that has burnt longest
    }
    if (w->burning)
        put_out(*w);
    *w = {true, at, now, 0, {}};
    int started = 0;
    for (int i = 0; i < kEffectCount; ++i) {
        const Effect& e = kEffects[i];
        w->effects[i] = start_effect(e.name, {at.x + e.east * size, at.y + e.north * size, at.z + e.up}, e.scale * size);
        started += w->effects[i] != 0;
    }
    log("a wreck burns at %.1f %.1f %.1f: %d of %d effects started", at.x, at.y, at.z, started, kEffectCount);
}

void burn(Wreck& w, std::uint64_t now, std::uint64_t duration, float size)
{
    const std::uint64_t age = now - w.began;
    if (age >= duration || g_dead)
        return put_out(w);
    const float t = static_cast<float>(age) / static_cast<float>(duration);
    const float fire = t < 0.5f ? 1.0f : (std::max)(0.0f, 1.0f - (t - 0.5f) / 0.25f);
    const bool rescale = now - w.scaled >= 250;
    if (rescale)
        w.scaled = now;
    int climber = 0;
    for (int i = 0; i < kEffectCount; ++i) {
        const Effect& e = kEffects[i];
        int& handle = w.effects[i];
        if (!handle)
            continue;
        // Smoke keeps its size to the end and its streams stop one after another over the last quarter:
        // shrunk, the column came apart into separate puffs (the user's picture, 2026-12-20).
        if (e.fire ? fire <= 0.0f : t > 0.75f + 0.25f * static_cast<float>(i % 8) / 8.0f) {
            Call().i32(handle).i32(0).run(n_stop_looped);
            handle = 0;
            continue;
        }
        if (rescale)
            Call().i32(handle).f32(e.scale * size * (e.fire ? fire : 1.0f)).run(n_scale);
        if (e.climbs) { // each a step behind the last
            const std::uint64_t phase = (age + kClimbMs * climber++ / kClimbers) % kClimbMs;
            const float h = kColumn * size * static_cast<float>(phase) / static_cast<float>(kClimbMs);
            Call().i32(handle).point({w.at.x + e.east * size + h * kLean, w.at.y + e.north * size, w.at.z + h}).point({}).run(n_move);
        }
    }
}

// "test = N" in the settings: each new N sets off a plane explosion 25 m east of the player, which
// comes back through the hook as any other would.
void test()
{
    static int done = setting(L"test", 0, 0, INT_MAX);
    const int want = setting(L"test", 0, 0, INT_MAX);
    if (want == done)
        return;
    done = want;
    Call ped, coords;
    if (!ped.run(n_player_ped) || !coords.u64(ped.returns[0]).u64(ped.returns[1]).i32(0).run(n_coords))
        return;
    float xyz[3];
    std::memcpy(xyz, coords.returns, sizeof xyz); // a returned vector is three floats in a row
    const Point at{xyz[0] + 25.0f, xyz[1], xyz[2]};
    log("test: a plane explosion at %.1f %.1f %.1f", at.x, at.y, at.z);
    Call().point(at).i32(kPlaneTag).f32(0.0f).i32(1).i32(0).f32(0.5f).run(n_add_explosion); // no damage, heard, seen
}

void fireballs(std::uint64_t now); // below

// One tick. Its caller sees that only one runs at a time, on a thread where natives may be called.
void tick(std::uint64_t now)
{
    Explosion seen[std::size(g_seen)];
    AcquireSRWLockExclusive(&g_seen_lock);
    const int count = g_seen_count;
    std::copy(g_seen, g_seen + count, seen);
    g_seen_count = 0;
    ReleaseSRWLockExclusive(&g_seen_lock);

    const float size = static_cast<float>(setting(L"size", 100, 50, 300)) / 100.0f;
    const bool on = setting(L"enabled", 1, 0, 1) != 0;
    for (int i = 0; i < count; ++i) {
        const Explosion& e = seen[i];
        const bool aircraft = e.tag == kPlaneTag || (e.tag == kHeliTag && setting(L"helicopters", 1, 0, 1));
        if (aircraft || setting(L"log_explosions", 0, 0, 1))
            log("explosion %d at %.1f %.1f %.1f%s, entities %llx %llx %llx", e.tag, e.at.x, e.at.y, e.at.z, e.invisible ? " (invisible)" : "",
                e.refs[0], e.refs[1], e.refs[2]);
        if (!aircraft || !on || e.invisible)
            continue;
        // shortcut: the fire is put on the ground under the explosion, and one that blew up high in the
        // air gets none; follow the wreck's entity (the arguments hold it at +0x20) to do better.
        Point at = e.at;
        float ground = 0.0f;
        if (ground_under(at, ground)) {
            if (at.z - ground > kFallen) {
                log("%.0f m above the ground: no fire", at.z - ground);
                continue;
            }
            // The probe lands on the wreck itself (seen: a fire 6 m up, on the fuselage), so the lowest
            // of it and four 30 m out is the ground; one more than 12 m lower is a drop beside it.
            for (const auto& [east, north] : {std::pair{30.0f, 0.0f}, {-30.0f, 0.0f}, {0.0f, 30.0f}, {0.0f, -30.0f}}) {
                float beside = 0.0f;
                if (ground_under({at.x + east, at.y + north, at.z}, beside) && beside < ground && at.z - beside < 12.0f + (at.z - ground))
                    ground = beside;
            }
            at.z = ground - 0.3f; // the fires' own base is a little above their place
        }
        set_alight(at, now, size);
    }
    test();
    fireballs(now);
    const std::uint64_t duration = static_cast<std::uint64_t>(setting(L"duration", 180, 30, 600)) * 1000;
    for (Wreck& w : g_wrecks)
        if (w.burning)
            burn(w, now, on ? duration : 0, size);
}

// --- the game's own fireball ---
//
// A plane's explosion is drawn by the effect rules named below, which hold a duration (two floats,
// least and most, in seconds) and a playback rate (two more): 1.5 to 2 s at 1 to 1.5 times, the
// shortest and fastest of the vehicle explosions. Seen in the game on 2026-12-20: at 5 to 6 s and
// 0.5 the fireball is slower. The rules are loaded data, so they are found by their vtable.
//
// shortcut: found by reading through the process's writable memory on a thread of its own, since how
// the game finds a rule by name is not known; use the game's lookup when it is.
constexpr std::uint32_t kRuleVtableRva = 0x66D0B08;
constexpr std::size_t kRuleName = 0x20, kRuleTiming = 0x78; // char*; four floats: duration least, most, rate least, most
const char* const kFireballs[] = {"exp_grd_veh_plane", "exp_air_veh_plane", "exp_grd_veh_plane_lod", "exp_air_veh_plane_lod"};
struct Fireball {
    std::atomic<std::uint8_t*> rule{nullptr};
    float game[4] = {}; // as the game had it, written before `rule` is
    bool smoke = false; // its fireball part's curves are in g_keys
};
std::atomic<bool> g_looking{false};
Fireball g_fireballs[std::size(kFireballs)];

// Whether `at` is one of the rules; under a guard, as the memory may go while it is read.
int fireball_at(const std::uint8_t* at)
{
    __try {
        if (*reinterpret_cast<const std::uintptr_t*>(at) != g_base + kRuleVtableRva)
            return -1;
        const char* name = *reinterpret_cast<const char* const*>(at + kRuleName);
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(name, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
            return -1;
        for (int i = 0; i < static_cast<int>(std::size(kFireballs)); ++i)
            if (!std::strncmp(name, kFireballs[i], 40))
                return i;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return -1;
}

void find_in(const std::uint8_t* begin, std::size_t size)
{
    const std::uintptr_t vtable = g_base + kRuleVtableRva;
    __try {
        for (std::size_t o = 0; o + 0x90 <= size; o += 8) {
            if (*reinterpret_cast<const std::uintptr_t*>(begin + o) != vtable)
                continue;
            const int i = fireball_at(begin + o);
            if (i < 0 || g_fireballs[i].rule)
                continue;
            float t[4];
            std::memcpy(t, begin + o + kRuleTiming, sizeof t);
            if (!(t[0] > 0 && t[0] <= t[1] && t[1] < 60 && t[2] > 0 && t[2] <= t[3] && t[3] < 10))
                continue; // not the layout this knows
            std::memcpy(g_fireballs[i].game, t, sizeof t);
            g_fireballs[i].rule = const_cast<std::uint8_t*>(begin + o);
            log("%s found: %.2f to %.2f s at %.2f to %.2f", kFireballs[i], t[0], t[1], t[2], t[3]);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// From the first tick on: looks every half minute until all the rules are found, ten times at most
// (the game had 17 GiB of such memory, and a rule that is not loaded would have it read for ever).
DWORD WINAPI find_fireballs(void*)
{
    struct Done {
        ~Done() { g_looking = false; }
    } done;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    for (int tries = 0; tries < 10; ++tries) {
        MEMORY_BASIC_INFORMATION m{};
        for (std::uintptr_t a = 0x10000; VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof m); a = reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize)
            if (m.State == MEM_COMMIT && m.Protect == PAGE_READWRITE && m.Type == MEM_PRIVATE)
                find_in(static_cast<const std::uint8_t*>(m.BaseAddress), m.RegionSize);
        if (std::all_of(std::begin(g_fireballs), std::end(g_fireballs), [](const Fireball& f) { return f.rule.load() != nullptr; }))
            return 0;
        Sleep(30000);
    }
    log("not every fireball rule was found: those keep the game's speed");
    return 0;
}

// --- the fireball's smoke ---
//
// The cloud is the effect's "_fireball" part: an event of the rule's timeline (0x88 bytes each, the
// part's name at +0x40, its emitter rule at +0x50 and particle rule at +0x58). Its particles live 2.5
// to 3.2 s (the emitter rule's particleLife keyframes at +0xC8), glow for the first 63 % of that and
// are grey smoke after, fading at the end. Every curve over a particle's life is a keyframe property
// (0x40 bytes: vtable, keys, count, the property's name hash at +0x28) inside one of the particle
// rule's behaviours (array at +0x188); a key is 0x20 bytes: its time in 0..1, 1 / (time - the last
// key's time), then four values at +0x10.
//
// So that the fire plays as fast as before and the smoke then hangs: the life is made "smoke_time"
// times longer, every curve but colour and size is squeezed into the first part of it, and the last
// key of the size is made "smoke_size" times larger, so the cloud grows while it hangs. Seen in the
// game on 2026-12-20 at 5 times and 2.5 times (the user: yes, build it in).
constexpr std::uint32_t kEventVtableRva = 0x66D1590, kEmitterVtableRva = 0x66D0CA8, kParticleVtableRva = 0x66D0F60,
                        kKeysVtableRva = 0x66D0FD0, kSizeVtableRva = 0x66D2390;
constexpr std::uint32_t kLifeHash = 0x9FC4652B;                       // joaat("ptxEmitterRule:m_particleLifeKFP")
constexpr std::uint32_t kColourHashes[] = {0xE7851995, 0xC1444D14};   // the colour's two curves, which stay
enum class Curve : std::uint8_t { Life, Time, Size };
struct Key {
    float* at;
    float game[4];
    Curve curve;
};
Key g_keys[96];
int g_key_count = 0;

template <class T> T peek(const std::uint8_t* p, std::size_t offset)
{
    T value;
    std::memcpy(&value, p + offset, sizeof value);
    return value;
}

void keep_key(std::uint8_t* at, Curve curve)
{
    auto* floats = reinterpret_cast<float*>(at);
    if (g_key_count == static_cast<int>(std::size(g_keys)) ||
        std::any_of(g_keys, g_keys + g_key_count, [&](const Key& k) { return k.at == floats; }))
        return;
    Key& k = g_keys[g_key_count++];
    k.at = floats;
    k.curve = curve;
    std::memcpy(k.game, floats, sizeof k.game);
}

void keep_curve(const std::uint8_t* property, Curve curve)
{
    auto* keys = peek<std::uint8_t*>(property, 0x08);
    const int count = peek<std::uint16_t>(property, 0x10);
    if (!keys || count < 1 || count > 16)
        return;
    if (curve == Curve::Life) {
        const float least = peek<float>(keys, 0x10), most = peek<float>(keys, 0x14);
        if (count == 1 && least > 0 && least <= most && most < 10)
            keep_key(keys + 0x10, curve);
    } else if (curve == Curve::Size) {
        if (count > 1)
            keep_key(keys + (count - 1) * 0x20 + 0x10, curve);
    } else {
        for (int i = 1; i < count; ++i)
            keep_key(keys + i * 0x20, curve);
    }
}

// Collects the curves of a rule's fireball part; under a guard, as the memory may go while it is read.
void keep_smoke(const std::uint8_t* rule)
{
    __try {
        auto* const* events = peek<const std::uint8_t* const*>(rule, 0x38);
        const int count = peek<std::uint16_t>(rule, 0x40);
        for (int n = 0; events && n < count && n < 32; ++n) {
            const std::uint8_t* event = events[n];
            if (peek<std::uintptr_t>(event, 0) != g_base + kEventVtableRva)
                continue;
            const char* name = peek<const char*>(event, 0x40);
            const std::size_t length = std::strlen(name);
            if (length < 9 || std::strcmp(name + length - 9, "_fireball"))
                continue;
            const std::uint8_t* emitter = peek<const std::uint8_t*>(event, 0x50);
            const std::uint8_t* particle = peek<const std::uint8_t*>(event, 0x58);
            if (peek<std::uintptr_t>(emitter, 0) != g_base + kEmitterVtableRva || peek<std::uintptr_t>(particle, 0) != g_base + kParticleVtableRva)
                continue;
            if (peek<std::uintptr_t>(emitter, 0xC8) == g_base + kKeysVtableRva && peek<std::uint32_t>(emitter, 0xC8 + 0x28) == kLifeHash)
                keep_curve(emitter + 0xC8, Curve::Life);
            auto* const* behaviours = peek<const std::uint8_t* const*>(particle, 0x188);
            const int behaviour_count = peek<std::uint16_t>(particle, 0x190);
            for (int b = 0; behaviours && b < behaviour_count && b < 32; ++b) {
                const std::uint8_t* behaviour = behaviours[b];
                const bool size = peek<std::uintptr_t>(behaviour, 0) == g_base + kSizeVtableRva;
                // Its properties come first; the next pointer into the title that is not one ends them
                // (behaviours lie one behind the other, and the next one's are not this particle's).
                for (std::size_t o = 8; o + 0x40 <= 0x400;) {
                    const auto q = peek<std::uintptr_t>(behaviour, o);
                    if (q == g_base + kKeysVtableRva) {
                        const auto hash = peek<std::uint32_t>(behaviour, o + 0x28);
                        if (size && (o == 0x08 || o == 0x48)) // the least and the most size
                            keep_curve(behaviour + o, Curve::Size);
                        else if (std::find(std::begin(kColourHashes), std::end(kColourHashes), hash) == std::end(kColourHashes))
                            keep_curve(behaviour + o, Curve::Time);
                        o += 0x40;
                    } else if (q - g_base < native_hook::kImageSize) {
                        break;
                    } else {
                        o += 8;
                    }
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void set_keys(float time, float size)
{
    for (int i = 0; i < g_key_count; ++i) {
        const Key& k = g_keys[i];
        float want[4] = {k.game[0], k.game[1], k.game[2], k.game[3]};
        if (k.curve == Curve::Life)
            want[0] *= time, want[1] *= time;
        else if (k.curve == Curve::Time)
            want[0] /= time, want[1] *= time;
        else
            for (float& v : want)
                v *= size;
        __try {
            if (std::memcmp(k.at, want, sizeof want))
                std::memcpy(k.at, want, sizeof want);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
}

// Twice a second: the rules get the game's duration times "fireball" percent and its rate divided by
// it, and the fireball part's curves "smoke_time" and "smoke_size".
void fireballs(std::uint64_t now)
{
    static std::uint64_t did = 0;
    static int looked = 0;
    if (now - did < 500)
        return;
    did = now;
    const bool all = std::all_of(std::begin(g_fireballs), std::end(g_fireballs), [](const Fireball& f) { return f.rule.load() != nullptr; });
    if (!all && looked < 3 && !g_looking.exchange(true)) {
        ++looked;
        if (HANDLE thread = CreateThread(nullptr, 0, &find_fireballs, nullptr, 0, nullptr))
            CloseHandle(thread);
        else
            g_looking = false;
    }
    const float by = static_cast<float>(setting(L"fireball", 300, 100, 600)) / 100.0f;
    for (std::size_t i = 0; i < std::size(g_fireballs); ++i) {
        Fireball& f = g_fireballs[i];
        std::uint8_t* rule = f.rule;
        if (!rule)
            continue;
        if (fireball_at(rule) != static_cast<int>(i)) { // the game let the effects go: all of it is stale
            log("%s is no longer there: looking again", kFireballs[i]);
            g_key_count = 0;
            for (Fireball& other : g_fireballs) {
                other.rule = nullptr;
                other.smoke = false;
            }
            return;
        }
        if (!f.smoke) {
            f.smoke = true;
            const int before = g_key_count;
            keep_smoke(rule);
            log("%s: %d curves of its fireball part", kFireballs[i], g_key_count - before);
        }
        const float want[4] = {f.game[0] * by, f.game[1] * by, f.game[2] / by, f.game[3] / by};
        __try {
            if (std::memcmp(rule + kRuleTiming, want, sizeof want))
                std::memcpy(rule + kRuleTiming, want, sizeof want);
            // The distances the effect fades from and stops being drawn at: the game's are 575 and 600 m.
            // Written by hand into the running game on 2026-12-20, the explosion then showed from far off.
            const float reach[2] = {3500.0f, 4000.0f};
            if (std::memcmp(rule + 0xA4, reach, sizeof reach))
                std::memcpy(rule + 0xA4, reach, sizeof reach);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    set_keys(static_cast<float>(setting(L"smoke_time", 500, 100, 1000)) / 100.0f, static_cast<float>(setting(L"smoke_size", 250, 100, 400)) / 100.0f);
}

// --- the tick ---
//
// The tick rides on natives the game's own scripts call all the time: their handlers are detoured,
// and a call that comes from the title's code (the script VM, so a script is current) runs the tick
// first, at most 60 times a second and on one thread at a time. A handler can be detoured once, so
// these are none of x3GPS's, and never PLAYER_PED_ID, which other mods detour. They are x3QoL's six,
// which were seen ticking (six others, picked unseen, were never called by the game): the two mods
// cannot both tick this way, but with a script extender loaded neither needs to (see below).
constexpr Site kTickNatives[] = {
    Site {"PLAYER::PLAYER_ID", 0x022D3120, 6, 0x8f010f00e3b4ee83ULL},
    Site {"ENTITY::DOES_ENTITY_EXIST", 0x03C07510, 6, 0x8f00ff00e3b4d353ULL},
    Site {"ENTITY::IS_ENTITY_DEAD", 0x03C0DDB0, 6, 0x8f00ff00e3b4d353ULL},
    Site {"PLAYER::IS_PLAYER_PLAYING", 0x04503310, 6, 0x8f010f00e3b4ee83ULL},
    Site {"MISC::GET_FRAME_COUNT", 0x03E85700, 5, 0xfd28db757896511cULL},
    Site {"ENTITY::GET_ENTITY_COORDS", 0x03C09D00, 7, 0xe38bd9e43fe79752ULL},
};
using Handler = void (*)(Frame*);
Handler g_tick_original[std::size(kTickNatives)] = {};
std::atomic<bool> g_tick_seen[std::size(kTickNatives)] = {};
std::atomic_flag g_ticking = ATOMIC_FLAG_INIT;
std::atomic<std::uint64_t> g_ticked{0};

void tick_from(void* caller, int which)
{
    static thread_local bool inside = false; // the tick calls natives itself
    if (inside || g_dead || reinterpret_cast<std::uintptr_t>(caller) - g_base >= native_hook::kImageSize)
        return;
    const std::uint64_t now = GetTickCount64();
    if (now - g_ticked < 16 || g_ticking.test_and_set())
        return;
    g_ticked = now;
    inside = true;
    if (!g_tick_seen[which].exchange(true))
        log("ticks come from %s", kTickNatives[which].name);
    tick(now);
    inside = false;
    g_ticking.clear();
}

template <int N> void tick_hook(Frame* frame)
{
    while (!g_tick_original[N]) // called between the patch and the store of what it returned
        _mm_pause();
    tick_from(_ReturnAddress(), N);
    g_tick_original[N](frame);
}
constexpr Handler kTickHooks[std::size(kTickNatives)] = {&tick_hook<0>, &tick_hook<1>, &tick_hook<2>,
                                                          &tick_hook<3>, &tick_hook<4>, &tick_hook<5>};

HMODULE g_self = nullptr;
std::wstring beside(const wchar_t* file)
{
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(g_self, path, MAX_PATH);
    std::wstring dir(path);
    return dir.substr(0, dir.find_last_of(L'\\') + 1) + file;
}

// --- a script extender's tick ---
//
// ViceHook runs a function registered with it on the game's script thread. When one is loaded the
// tick comes from there and no native is detoured for it (as x3GPS does). The exports are looked up
// by name in the running game, so this links to nothing and runs without it.
using ScriptWait = void (*)(DWORD);
using ScriptRegister = void (*)(HMODULE, void (*)());
ScriptWait g_extender_wait = nullptr;

void extender_script()
{
    log("ticks come from ViceHook's script thread");
    for (int idle = 0; idle < 1000;) {
        const std::uint64_t now = GetTickCount64();
        if (!g_dead && !g_ticking.test_and_set()) {
            g_ticked = now ? now : 1;
            tick(now);
            g_ticking.clear();
        }
        g_extender_wait(16);
        idle = GetTickCount64() == now ? idle + 1 : 0; // a wait that does not wait would hold the script thread here
    }
    log("ViceHook's scriptWait does not wait: x3Inferno stops ticking");
}

// True when the tick was handed to a loaded script extender. It is loaded after the mods: ten seconds.
bool extender_tick()
{
    HMODULE vice = nullptr;
    for (int i = 0; i < 200 && !(vice = GetModuleHandleW(L"ViceHook.dll")); ++i)
        Sleep(50);
    const FARPROC wait = vice ? GetProcAddress(vice, "scriptWait") : nullptr, enrol = vice ? GetProcAddress(vice, "scriptRegister") : nullptr;
    if (!wait || !enrol)
        return false;
    g_extender_wait = std::bit_cast<ScriptWait>(wait);
    std::bit_cast<ScriptRegister>(enrol)(g_self, &extender_script);
    return true;
}

// The runner loads its mods before the title is mapped: wait for the title, then for its code.
DWORD WINAPI start(void*)
{
    g_ini = beside(L"x3inferno.ini");
    g_log = _wfopen(beside(L"x3inferno.log").c_str(), L"w");
    x3inferno_menu(g_self);
    for (int i = 0; i < 12000 && !(g_base = native_hook::title_base()); ++i) // ten minutes
        Sleep(50);
    if (!g_base) {
        log("no 1.0.2.1 title was mapped: x3Inferno does nothing");
        return 0;
    }
    for (int i = 0; i < 1200 && !g_add_explosion; ++i) { // a minute
        g_add_explosion = static_cast<AddExplosion>(
            native_hook::detour(g_base + kAddExplosion.rva, kAddExplosion.stolen, kAddExplosion.hash, &add_explosion));
        if (!g_add_explosion)
            Sleep(50);
    }
    if (!g_add_explosion) {
        log("the game's add-explosion is not the expected code (another build, or already hooked): x3Inferno does nothing");
        return 0;
    }
    if (extender_tick()) {
        log("x3Inferno " X3INFERNO_VERSION ": watching for aircraft explosions, with ViceHook's tick");
        return 0;
    }
    int ticks = 0;
    for (std::size_t i = 0; i < std::size(kTickNatives); ++i) {
        const Site& n = kTickNatives[i];
        g_tick_original[i] = static_cast<Handler>(native_hook::detour(g_base + n.rva, n.stolen, n.hash, kTickHooks[i]));
        if (g_tick_original[i])
            ++ticks;
        else
            log("%s is not the expected code: no tick from it", n.name);
    }
    log(ticks ? "x3Inferno " X3INFERNO_VERSION ": watching for aircraft explosions" : "x3Inferno " X3INFERNO_VERSION ": nothing to tick from, so it does nothing");
    for (int i = 0; ticks && i < 6000 && !g_ticked; ++i) // five minutes
        Sleep(50);
    if (ticks && !g_ticked)
        log("no tick in five minutes: the game's scripts call none of the tick natives");
    return 0;
}

} // namespace

const wchar_t* x3inferno_ini() { return g_ini.c_str(); }

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, void*)
{
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = self;
        DisableThreadLibraryCalls(self);
        if (HANDLE thread = CreateThread(nullptr, 0, &start, nullptr, 0, nullptr))
            CloseHandle(thread);
    }
    return TRUE;
}
