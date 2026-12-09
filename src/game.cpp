#include "game.h"
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace game {
namespace {
    const std::uint8_t* g_exe = nullptr;
    bool g_ready = false;
    char g_status[160] = "not checked yet";

    // ---- the site (offsets from the site object, build 9b728dc85f75)
    constexpr std::uintptr_t kMaterials = 0x3090;       // std::vector<Material>, 0x170 each, std::string name first
    constexpr std::uintptr_t kMaterialSize = 0x170;
    constexpr std::uintptr_t kBodies = 0x48C0;          // Jolt BodyInterface; +0x28 -> physics holder, its +0x38 the system
    constexpr std::uintptr_t kGravelShare = 0x59E0;     // rock.toml [blast] gravel_share (float, the blast block is +0x59D8)
    constexpr std::uintptr_t kRocks = 0x11938;          // std::vector<Rock>, 0x480 each
    constexpr std::uintptr_t kRockSize = 0x480;
    constexpr std::uintptr_t kMachines = 0x14EE0;       // std::vector<Machine*>
    constexpr std::uintptr_t kLocalPlayer = 0x153B4;    // int: 0 = the host (or alone)
    constexpr std::uintptr_t kNetworked = 0x15A88;      // byte: a game with others
    constexpr std::uintptr_t kContainers = 0x15DE0;     // std::vector<Container>, 0x360 each, +0x108 the load
    constexpr std::uintptr_t kContainerSize = 0x360, kContainerLoad = 0x108;

    // inside a rock (the game's "needle: rock" log line, dirttown.exe+0x10E4500, prints these)
    constexpr std::uintptr_t rBody = 0x00, rHalf = 0x10, rVolume = 0x20, rMaterial = 0x2C, rDynamic = 0x1BE, rEmerged = 0x2BC;
    // inside a Jolt body
    constexpr std::uintptr_t bPos = 0x00, bId = 0x80;
    // a machine: vtable +0, std::string name +8, vtable slot 22 its position (GCC: hidden return first, then this)
    constexpr int kVtPosition = 22;

    // the machines that carry a load (vtable offsets) and where each keeps its bed's container number
    constexpr std::uint32_t VT_WALKER = 0x1D7F260;                  // a player on foot
    constexpr std::uint32_t VT_HAULER = 0x1D7EDE0, VT_TIPPER = 0x1D80080, VT_HOOKLIFT = 0x1D802C0, VT_TRAILER = 0x1D7F970;
    constexpr std::uintptr_t kHaulerContainer = 0xDA0;              // as +0x118EF70 reads it
    constexpr std::uintptr_t kHookBox = 0xF80;                      // hook truck: the box it carries (a machine)
    constexpr std::uintptr_t kTipContainer = 0x1394;                // as +0x118F470 reads it
    constexpr std::uintptr_t kTrailerContainer = 0x1260;

    // ---- the game routines, and their first 16 bytes on this build
    struct Routine { const char* name; std::uint32_t rva; std::uint8_t head[16]; bool ok; };
    Routine kRoutines[] = {
        { "hauler fill", 0x118EF70, { 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0x98 } },
        { "tipper fill", 0x118F470, { 0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00 } },
        { "aboard",      0x278A10,  { 0x4C, 0x8B, 0x51, 0x20, 0x48, 0x8B, 0x51, 0x28, 0x49, 0x89, 0xC8, 0x4C, 0x39, 0xD2, 0x0F, 0x84 } },
        { "rock shot",   0xD13890,  { 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0xC5, 0xFA, 0x10, 0x15, 0xBA, 0xDC } },
    };
    enum { R_FILL_HAULER, R_FILL_TIPPER, R_ABOARD, R_SHOT };

    std::uintptr_t Fn(int r) { return g_ready && kRoutines[r].ok ? reinterpret_cast<std::uintptr_t>(g_exe) + kRoutines[r].rva : 0; }

    struct GStr { const char* p; std::uint64_t n; };    // libstdc++ std::string: data pointer, length

    std::uintptr_t Physics(std::uintptr_t s) {
        std::uintptr_t holder = 0, sys = 0;
        if (!Rd(s + kBodies + 0x28, holder) || !holder || !Rd(holder + 0x38, sys)) return 0;
        return sys;
    }
    // the Jolt body of an id (its manager: { count, capacity, Body** } at the system's +0xD8; odd pointer = free slot)
    std::uintptr_t Body(std::uintptr_t phys, std::uint32_t id) {
        std::uintptr_t bm = 0, arr = 0, b = 0; std::uint64_t n = 0; std::uint32_t got = 0;
        if (!phys || !Rd(phys + 0xD8, bm) || !bm || !Rd(bm, n) || !Rd(bm + 0x10, arr) || !arr) return 0;
        std::uint32_t i = id & 0x7FFFFF;
        if (i >= n || !Rd(arr + std::uintptr_t(i) * 8, b) || !b || (b & 1) || !Rd(b + bId, got) || got != id) return 0;
        return b;
    }
    bool BodyPos(std::uintptr_t phys, std::uint32_t id, V3& p) {
        std::uintptr_t b = Body(phys, id);
        double v[3];
        if (!b || !CopyIn(b + bPos, v, sizeof v)) return false;
        if (!std::isfinite(v[0]) || !std::isfinite(v[1]) || !std::isfinite(v[2])) return false;
        p = { v[0], v[1], v[2] };
        return true;
    }
    bool VectorOf(std::uintptr_t at, std::uintptr_t stride, std::size_t maxN, std::uintptr_t& begin, std::size_t& n) {
        std::uintptr_t b = 0, e = 0;
        if (!Rd(at, b) || !Rd(at + 8, e)) return false;
        if (!b && !e) { begin = 0; n = 0; return true; }
        if (!b || e < b || (e - b) % stride || (e - b) / stride > maxN) return false;
        begin = b; n = (e - b) / stride;
        return true;
    }
    // one rock of the list; false when it has no body (gone, or never had one) or cannot be read
    bool ReadRock(std::uintptr_t phys, std::uintptr_t begin, std::size_t i, Rock& r) {
        std::uintptr_t a = begin + i * kRockSize;
        std::int32_t body = -1; std::uint8_t dyn = 0, em = 0;
        if (!Rd(a + rBody, body) || body == -1 || !Rd(a + rDynamic, dyn) || !Rd(a + rEmerged, em)) return false;
        r.index = i; r.body = std::uint32_t(body); r.moving = dyn != 0; r.emerged = em != 0;
        if (!CopyIn(a + rHalf, r.half, sizeof r.half) || !Rd(a + rVolume, r.volume) || !Rd(a + rMaterial, r.material)) return false;
        return BodyPos(phys, r.body, r.pos);
    }
    bool OutOfGround(const Rock& r) { return r.moving || r.emerged; }

    // ---- the calls into the game, each alone in a function so its fault guard holds no C++ objects
    using ShotFn = void (*)(std::uintptr_t site, const void* where, const void* params);
    using FillFn = double (*)(std::uintptr_t site, std::uintptr_t machine, int material, double m3);
    using AboardFn = double (*)(std::uintptr_t load);

    // fires the shot with gravel_share at 1 for its length, and puts the site's own value back whatever happens.
    // 0: done, 1: the game faulted, 2: the share could not be set
    int FireShot(std::uintptr_t s, std::uintptr_t fn, const double* where, const std::uint8_t* params) {
        float old = 0;
        if (!Rd(s + kGravelShare, old) || !Wr(s + kGravelShare, 1.0f)) return 2;
        int rc = 0;
        __try { reinterpret_cast<ShotFn>(fn)(s, where, params); }
        __except (EXCEPTION_EXECUTE_HANDLER) { rc = 1; }
        Wr(s + kGravelShare, old);
        return rc;
    }
    bool CallFill(std::uintptr_t fn, std::uintptr_t s, std::uintptr_t m, int mat, double m3) {
        __try { reinterpret_cast<FillFn>(fn)(s, m, mat, m3); return true; }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }
    double CallAboard(std::uintptr_t fn, std::uintptr_t load) {
        __try { return reinterpret_cast<AboardFn>(fn)(load); }
        __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
    }

    std::uintptr_t ContainerLoad(std::uintptr_t s, int c) {
        std::uintptr_t begin = 0; std::size_t n = 0;
        if (c < 0 || !VectorOf(s + kContainers, kContainerSize, 100000, begin, n) || std::size_t(c) >= n) return 0;
        return begin + std::uintptr_t(c) * kContainerSize + kContainerLoad;
    }
}

// ---------------------------------------------------------------------------------------------------------------
bool CopyIn(std::uintptr_t addr, void* dst, std::size_t n) {
    if (!addr) return false;
    __try { memcpy(dst, reinterpret_cast<const void*>(addr), n); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool CopyOut(std::uintptr_t addr, const void* src, std::size_t n) {
    if (!addr) return false;
    __try { memcpy(reinterpret_cast<void*>(addr), src, n); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

bool Init(const std::uint8_t* exe) {
    g_exe = exe;
    int bad = 0;
    char list[96] = "";
    for (auto& r : kRoutines) {
        std::uint8_t now[16];
        r.ok = CopyIn(reinterpret_cast<std::uintptr_t>(exe) + r.rva, now, sizeof now) && !memcmp(now, r.head, sizeof now);
        if (!r.ok) { ++bad; if (strlen(list) + strlen(r.name) + 3 < sizeof list) { if (list[0]) strcat(list, ", "); strcat(list, r.name); } }
    }
    g_ready = bad == 0;
    if (g_ready) snprintf(g_status, sizeof g_status, "build %s: all %zu game routines where expected", kBuild,
                          sizeof kRoutines / sizeof kRoutines[0]);
    else snprintf(g_status, sizeof g_status, "not build %s (%d routine(s) differ: %s): everything stays off", kBuild, bad, list);
    return g_ready;
}
bool Ready() { return g_ready; }
const char* Status() { return g_status; }

// ---- the site
bool SiteOk(std::uintptr_t s) {
    std::uintptr_t b; std::size_t n;
    return s && VectorOf(s + kMachines, 8, 4096, b, n) && n > 0;
}
bool Guest(std::uintptr_t s) {
    std::uint8_t net = 0; std::int32_t me = 0;
    return Rd(s + kNetworked, net) && Rd(s + kLocalPlayer, me) && net && me != 0;
}
bool Networked(std::uintptr_t s) {
    std::uint8_t net = 0;
    return Rd(s + kNetworked, net) && net;
}
std::size_t MachineCount(std::uintptr_t s) {
    std::uintptr_t b; std::size_t n;
    return VectorOf(s + kMachines, 8, 4096, b, n) ? n : 0;
}
std::uintptr_t Machine(std::uintptr_t s, std::size_t i) {
    std::uintptr_t b, m = 0; std::size_t n;
    if (!VectorOf(s + kMachines, 8, 4096, b, n) || i >= n || !Rd(b + i * 8, m)) return 0;
    return m;
}
bool MachineName(std::uintptr_t m, char* out, std::size_t n) {
    GStr g{};
    if (!n || !Rd(m + 8, g) || !g.p || g.n == 0 || g.n > 64) return false;
    std::size_t len = std::size_t(g.n) < n - 1 ? std::size_t(g.n) : n - 1;
    if (!CopyIn(reinterpret_cast<std::uintptr_t>(g.p), out, len)) return false;
    out[len] = 0;
    return true;
}
namespace { bool PosCall(std::uintptr_t m, double* v) {
    using PosFn = void (*)(double*, std::uintptr_t);
    __try { (*reinterpret_cast<PosFn**>(m))[kVtPosition](v, m); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
} }
bool MachinePos(std::uintptr_t m, V3& p) {
    if (!m) return false;
    alignas(32) double v[4] = {};
    if (!PosCall(m, v) || !std::isfinite(v[0]) || !std::isfinite(v[1]) || !std::isfinite(v[2])) return false;
    p = { v[0], v[1], v[2] };
    return true;
}
std::uint32_t VtableRva(std::uintptr_t m) {
    std::uintptr_t vt = 0;
    if (!Rd(m, vt) || vt < reinterpret_cast<std::uintptr_t>(g_exe)) return 0;
    return std::uint32_t(vt - reinterpret_cast<std::uintptr_t>(g_exe));
}

bool IsWalker(std::uintptr_t m) {
    if (VtableRva(m) == VT_WALKER) return true;
    char name[48];
    return MachineName(m, name, sizeof name) && !strncmp(name, "walker", 6);   // "walker", "walker_7"
}

int MaterialCount(std::uintptr_t s) {
    std::uintptr_t b; std::size_t n;
    return VectorOf(s + kMaterials, kMaterialSize, 64, b, n) ? int(n) : 0;
}
bool MaterialName(std::uintptr_t s, int i, char* out, std::size_t n) {
    std::uintptr_t b; std::size_t cnt;
    GStr g{};
    if (!n || i < 0 || !VectorOf(s + kMaterials, kMaterialSize, 64, b, cnt) || std::size_t(i) >= cnt) return false;
    if (!Rd(b + std::uintptr_t(i) * kMaterialSize, g) || !g.p || !g.n || g.n > 40) return false;
    std::size_t len = std::size_t(g.n) < n - 1 ? std::size_t(g.n) : n - 1;
    if (!CopyIn(reinterpret_cast<std::uintptr_t>(g.p), out, len)) return false;
    out[len] = 0;
    return true;
}
int MaterialIndex(std::uintptr_t s, const char* name) {
    char nm[48];
    for (int i = 0, n = MaterialCount(s); i < n; ++i)
        if (MaterialName(s, i, nm, sizeof nm) && !_stricmp(nm, name)) return i;
    return -1;
}

// ---- rocks
std::size_t RockCount(std::uintptr_t s) {
    std::uintptr_t b; std::size_t n;
    return VectorOf(s + kRocks, kRockSize, 200000, b, n) ? n : 0;
}
int RocksNear(std::uintptr_t s, const V3& c, double r, bool bedded, Rock* out, int max, int* total, RockTally* tally) {
    if (total) *total = 0;
    if (tally) *tally = {};
    std::uintptr_t begin; std::size_t n;
    std::uintptr_t phys = Physics(s);
    if (!phys || !VectorOf(s + kRocks, kRockSize, 200000, begin, n)) return 0;
    const double r2 = r * r;
    int got = 0, all = 0;
    for (std::size_t i = 0; i < n; ++i) {
        Rock k;
        if (!ReadRock(phys, begin, i, k)) continue;
        const double d2 = Dist2(k.pos, c);
        if (d2 > r2) continue;
        if (tally) { if (k.moving) ++tally->moving; else if (k.emerged) ++tally->out; else ++tally->bedded; }
        if (!OutOfGround(k) && !bedded) continue;
        ++all;
        // keep the nearest `max`, in order (insertion: max is small)
        int at = got;
        while (at > 0 && Dist2(out[at - 1].pos, c) > d2) --at;
        if (at >= max) continue;
        int last = got < max ? got : max - 1;
        for (int j = last; j > at; --j) out[j] = out[j - 1];
        out[at] = k;
        if (got < max) ++got;
    }
    if (total) *total = all;
    return got;
}

bool RockToGravel(std::uintptr_t s, const Rock& r, char* err, std::size_t n) {
    const std::uintptr_t fn = Fn(R_SHOT);
    if (!fn) { snprintf(err, n, "the game's rock shot is not where this build has it"); return false; }
    if (Guest(s)) { snprintf(err, n, "in someone else's game the host decides"); return false; }
    // the rock must still be the same rock (the list moves as rocks come and go)
    std::uintptr_t begin; std::size_t cnt;
    std::uintptr_t phys = Physics(s);
    Rock now;
    if (!VectorOf(s + kRocks, kRockSize, 200000, begin, cnt) || r.index >= cnt ||
        !ReadRock(phys, begin, r.index, now) || now.body != r.body) {
        snprintf(err, n, "rock %u is no longer there", r.body);
        return false;
    }
    // the shot, the way the crusher's jaw makes one: centred on the rock's body, only bodies (+0x34: no crater in the
    // ground, +0x35: no soil thrown), a reach just past the rock so its neighbours stay whole
    float big = now.half[0] > now.half[1] ? now.half[0] : now.half[1];
    if (now.half[2] > big) big = now.half[2];
    float reach = big * 1.25f + 0.15f;
    if (!(reach > 0.4f)) reach = 0.4f;
    if (reach > 3.5f) reach = 3.5f;
    alignas(32) double where[4] = { now.pos.x, now.pos.y, now.pos.z, now.pos.z };   // a Jolt DVec3 keeps z twice
    alignas(32) std::uint8_t params[0x60] = {};
    const float lift = 0.1f; const std::int32_t pieces = 2;
    memcpy(params + 0x00, &lift, 4);
    memcpy(params + 0x08, &reach, 4);
    memcpy(params + 0x28, &pieces, 4);
    params[0x34] = 1;
    params[0x35] = 1;
    switch (FireShot(s, fn, where, params)) {
    case 1: snprintf(err, n, "the game faulted in the rock shot"); return false;
    case 2: snprintf(err, n, "the blast settings could not be changed"); return false;
    }
    // did it go? the same body id still in the list means the shot left it
    if (VectorOf(s + kRocks, kRockSize, 200000, begin, cnt)) {
        phys = Physics(s);
        for (std::size_t i = 0; i < cnt; ++i) {
            Rock k;
            if (ReadRock(phys, begin, i, k) && k.body == r.body) {
                snprintf(err, n, "the shot left rock %u whole (reach %.2f m, %s)", r.body, reach,
                         now.moving ? "moving" : now.emerged ? "out of the ground" : "in the ground");
                return false;
            }
        }
    }
    snprintf(err, n, "rock %u (%.2f m3, %s) shot with reach %.2f m", r.body, now.volume,
             now.moving ? "moving" : now.emerged ? "out of the ground" : "in the ground", reach);
    return true;
}

// ---- beds
const char* BedName(BedKind k) {
    switch (k) {
    case BedKind::Hauler: return "hauler bed";
    case BedKind::Tipper: return "tipper box";
    case BedKind::Trailer: return "trailer";
    default: return "bed";
    }
}
bool BedOf(std::uintptr_t m, Bed& b) {
    const std::uint32_t vt = VtableRva(m);
    if (!b.machine) b.machine = m;
    if (vt == VT_HOOKLIFT) {
        std::uintptr_t box = 0;
        if (!Rd(m + kHookBox, box) || !box) return false;          // a hook truck with nothing on its hook
        return BedOf(box, b);
    }
    if (vt == VT_HAULER) {
        b.box = m; b.kind = BedKind::Hauler;
        b.fillable = Rd(m + kHaulerContainer, b.container) && b.container >= 0;
        return true;
    }
    if (vt == VT_TIPPER) {
        b.box = m; b.kind = BedKind::Tipper;
        b.fillable = Rd(m + kTipContainer, b.container) && b.container >= 0;
        return true;
    }
    if (vt == VT_TRAILER) {
        b.box = m; b.kind = BedKind::Trailer;
        Rd(m + kTrailerContainer, b.container);
        b.fillable = false;                                        // no fill of the game's found for trailers yet
        return true;
    }
    return false;
}
double Aboard(std::uintptr_t s, const Bed& b) {
    const std::uintptr_t fn = Fn(R_ABOARD), load = ContainerLoad(s, b.container);
    if (!fn || !load) return -1;
    return CallAboard(fn, load);
}
double FillBed(std::uintptr_t s, const Bed& b, int material, double m3, char* err, std::size_t n) {
    const std::uintptr_t fn = b.kind == BedKind::Hauler ? Fn(R_FILL_HAULER) : b.kind == BedKind::Tipper ? Fn(R_FILL_TIPPER) : 0;
    if (!b.fillable || !fn) { snprintf(err, n, "the game has no fill for a %s", BedName(b.kind)); return -1; }
    // the fill is the one a site file's fill_m3 uses when a site is built: nothing says it reaches the other players
    if (Networked(s)) { snprintf(err, n, "not in a game with others (the fill may not reach their games)"); return -1; }
    if (material < 0 || material >= MaterialCount(s)) { snprintf(err, n, "no material %d", material); return -1; }
    if (!(m3 > 0) || m3 > 60) { snprintf(err, n, "%.1f m3 is not a load", m3); return -1; }
    if (!ContainerLoad(s, b.container)) { snprintf(err, n, "container %d is not on the site's list", b.container); return -1; }
    const double before = Aboard(s, b);
    if (!CallFill(fn, s, b.box, material, m3)) { snprintf(err, n, "the game faulted in the %s fill", BedName(b.kind)); return -1; }
    const double after = Aboard(s, b);
    const double laid = before >= 0 && after >= 0 ? after - before : 0;
    snprintf(err, n, "%.2f m3 laid in the %s (container %d), %.2f -> %.2f m3 aboard", laid, BedName(b.kind), b.container, before, after);
    return laid;
}
}  // namespace game
