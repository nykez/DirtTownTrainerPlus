#include "game.h"
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace game {
namespace {
    const std::uint8_t* g_exe = nullptr;
    bool g_ready = false;
    char g_status[200] = "not checked yet";
    SessionFn g_session = nullptr;

    // ---- the game routines Dirt Town Casual calls, and their first 16 bytes on a build
    struct Code { std::uint32_t rva; std::uint8_t head[16]; };
    // a routine with no address (0) is not known on that build: what needs it stays off there, the rest works
    enum { R_FILL_HAULER, R_FILL_TIPPER, R_ABOARD, R_SHOT, R_REMOVE, R_COUNT };
    const char* const kRoutineNames[R_COUNT] = { "hauler fill", "tipper fill", "aboard", "rock shot", "rock removal" };

    // ---- where a build keeps what this uses
    struct Build {
        const char* id;
        Code routine[R_COUNT];
        // the site (offsets from the site object)
        std::uintptr_t materials, materialSize;    // std::vector<Material>, std::string name first
        std::uintptr_t bodies;                     // Jolt BodyInterface; +0x28 -> physics holder, its +0x38 the system
        std::uintptr_t gravelShare;                // rock.toml [blast] gravel_share (float, the blast block +8)
        std::uintptr_t rocks, rockSize;            // std::vector<Rock>
        std::uintptr_t machines;                   // std::vector<Machine*>
        std::uintptr_t localPlayer;                // int: 0 = the host (or alone)
        std::uintptr_t networked;                  // byte: a game with others
        std::uintptr_t containers, containerSize, containerLoad;   // std::vector<Container>, its load (grains)
        // the Jolt system's body manager { count, capacity, Body** }: [system + bodyMgr], and when bodyMgrLock
        // [[system + bodyMgr] + 8] (from 5c25 the game goes through its body lock interface)
        std::uintptr_t bodyMgr; bool bodyMgrLock;
        int vtPosition;                            // the Machine vtable slot of its position (GCC: hidden return first)
        // the machines that carry a load (vtables, as offsets into dirttown.exe; 0: none on this build)
        std::uint32_t vtWalker, vtHauler, vtTipper, vtHooklift, vtTrailer;
        std::uintptr_t haulerContainer;            // as the hauler fill reads it
        std::uintptr_t hookBox;                    // hook truck: the box it carries (a machine)
        std::uintptr_t tipContainer;               // as the tipper fill reads it
        std::uintptr_t trailerContainer;
        // the machine's "bed info" (vtable byte offset, the Machine default that says "no bed"); 0: not on this build.
        // bedInfo(out, machine) fills 0x120 bytes: +0 the container (int), +0x100 a byte, 1 when there is a bed
        std::uintptr_t vtBedInfo; std::uint32_t bedInfoNone;
        // a Material's "hard" (byte: solid rock, which lies in a bed and never tips) and its "fines" (int: the loose
        // material it breaks to), and the site's volume of each material (std::vector<double>, by material).
        // matHard 0: not looked for on this build, so no material counts as hard there and no load is loosened
        std::uintptr_t matHard, matFines, ledger;
        // blasts: the site's drilled holes (std::vector<Bore>), its tick counter (int) and rock.toml [blast] radius
        // (float, the blast block's first field). bores 0: not looked for on this build, so no blast is seen there
        std::uintptr_t bores, boreSize, tick, blastRadius;
    };

    const Build kBuilds[] = {
        {
            // Dirt Town 0.2.0, Steam public from 2026-12-13 (Steam build 27366926). Next to 5c25: the site's fields from
            // the rocks on moved -0x660, the bodies and the blast block +0x20, machine fields +0x20, the bed info three
            // vtable slots down (+0x1C0), the position getter at slot 28. The rock removal is new here: the game's
            // own "this rock is gone" (site, index), found under its "rock leaves the world" log line
            "25c710534b58",
            {
                { 0x119DD40, { 0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0x08, 0x02, 0x00, 0x00, 0xC4 } },
                { 0x119E4A0, { 0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00 } },
                { 0x34B750,  { 0x4C, 0x8B, 0x51, 0x20, 0x48, 0x8B, 0x51, 0x28, 0x49, 0x89, 0xC8, 0x4C, 0x39, 0xD2, 0x0F, 0x84 } },
                { 0xD3CCC0,  { 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0xC5, 0xFA, 0x10, 0x15, 0xCE, 0xD7 } },
                { 0x121DEC0, { 0x57, 0x56, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x1C, 0xD2, 0x48, 0x89, 0xD7, 0x48, 0x8B } },
            },
            0x31D8, 0x170,          // materials (the fill's log line names them by these)
            0x4A20,                 // bodies (the needle log, +0x11038D0, asks them for each rock's position)
            0x5B70,                 // gravel share (the rock shot's crater routine +0xD33410 reads it once, as a 0..1 share)
            0x11590, 0x480,         // rocks (the needle log's list; the crusher's jaw +0xE045C0 reads the same)
            0x15110, 0x155B4, 0x15CA8,
            0x16000, 0x340, 0x108,  // containers (both fills: index * 0x340 + [site + 0x16000], + 0x108)
            0xF8, true,
            28,
            0x1E45630, 0x1E45070, 0x1E46660, 0x1E46970, 0,   // no trailer class with a container found on this build
            0xFE0, 0x11C0, 0x15F4, 0,
            0x1C0, 0x1ACE0F0,
            // materials.toml's reader (+0x621490) keeps hard at +0x40 and resolves fines into +0x44; both fills add
            // what they laid to [site + 0x1CDE8][material]
            0x40, 0x44, 0x1CDE8,
            // "firing %zu charges" (+0xCD8020) walks [site + 0x9B8] in steps of 0xA0 and writes each charged hole
            // the tick it goes off at; the site's tick (+0xD3E1C0) fires the ones whose tick has come, with the
            // radius at site+0x5B68, and prints site+0x16D44 as "tick %d"
            0x9B8, 0xA0, 0x16D44, 0x5B68,
        },
        {
            // Dirt Town 0.2.0, Steam public and staging 2026-12-10 .. 2026-12-13 (Steam build 27290801). Next to 9b728: site fields
            // moved, machine fields +0x220 (the tipper's +0x240), containers 0x340 now, the hauler fill rewritten around
            // the machine's own bed info, the position getter one vtable slot down
            "5c25db8fe242",
            {
                { 0x1133610, { 0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0x08, 0x02, 0x00, 0x00, 0xC4 } },
                { 0x1133D60, { 0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00 } },
                { 0x318810,  { 0x4C, 0x8B, 0x51, 0x20, 0x48, 0x8B, 0x51, 0x28, 0x49, 0x89, 0xC8, 0x4C, 0x39, 0xD2, 0x0F, 0x84 } },
                { 0xCD5690,  { 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0xC5, 0xFA, 0x10, 0x15, 0x0E, 0x3E } },
                { 0, {} },          // the rock removal was not looked for on this build
            },
            0x31D8, 0x170,          // materials (the fill's log line names them by these)
            0x4A00,                 // bodies (the needle log, +0x1099A90, asks them for each rock's position)
            0x5B50,                 // gravel share (the rock shot's crater routine +0xCCBDD0 reads it once, as a 0..1 share)
            0x11BF0, 0x480,         // rocks (the needle log's list)
            0x15770, 0x15C14, 0x16308,
            0x16660, 0x340, 0x108,  // containers (both fills: index * 0x340 + [site + 0x16660], + 0x108)
            0xF8, true,
            23,
            0x1DC36C0, 0x1DC3160, 0x1DC4600, 0x1DC48E0, 0,   // no trailer class with a container found on this build
            0xFC0, 0x11A0, 0x15D4, 0,
            0x190, 0x1A54B20,
        },
        {
            // Dirt Town 0.1.0, Steam public 2026-12-07 .. 2026-12-10
            "9b728dc85f75",
            {
                { 0x118EF70, { 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0x98 } },
                { 0x118F470, { 0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00 } },
                { 0x278A10,  { 0x4C, 0x8B, 0x51, 0x20, 0x48, 0x8B, 0x51, 0x28, 0x49, 0x89, 0xC8, 0x4C, 0x39, 0xD2, 0x0F, 0x84 } },
                { 0xD13890,  { 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0xC5, 0xFA, 0x10, 0x15, 0xBA, 0xDC } },
                { 0, {} },
            },
            0x3090, 0x170,
            0x48C0,
            0x59E0,
            0x11938, 0x480,
            0x14EE0, 0x153B4, 0x15A88,
            0x15DE0, 0x360, 0x108,
            0xD8, false,
            22,
            0x1D7F260, 0x1D7EDE0, 0x1D80080, 0x1D802C0, 0x1D7F970,
            0xDA0, 0xF80, 0x1394, 0x1260,
            0, 0,
        },
    };
    const Build* g_b = &kBuilds[0];
    bool g_ok[R_COUNT] = {};

    // inside a rock (the game's "needle: rock" log line prints these; the same on every build so far)
    constexpr std::uintptr_t rBody = 0x00, rHalf = 0x10, rVolume = 0x20, rMaterial = 0x2C, rDynamic = 0x1BE, rEmerged = 0x2BC;
    // inside a drilled hole (25c7): its collar (a Jolt DVec3), charged (byte), and the tick its charge goes off at
    // (int, below 0 until the detonator is pressed)
    constexpr std::uintptr_t oPos = 0x00, oCharged = 0x34, oFire = 0x84;
    // inside a Jolt body
    constexpr std::uintptr_t bPos = 0x00, bId = 0x80;
    // inside a bed's load (container + containerLoad), as the game's fill (+0x1A96DC0, a cell at a time through
    // +0x1A9B500) and its "aboard" read it on 25c7: the grid's size, a cell's size in metres, the cells. A cell is
    // 0x20 bytes and holds up to four layers: their materials in one dword (5 bits each, at bits 0, 8, 16 and 24;
    // the bits between are the cell's own) and their thicknesses in metres
    constexpr std::uintptr_t lNx = 0x00, lNz = 0x04, lDx = 0x10, lDz = 0x14, lCells = 0x20;
    constexpr std::uintptr_t cellSize = 0x20, cMats = 0x0C, cThick = 0x10;

    std::uintptr_t Fn(int r) { return g_ready && g_ok[r] ? reinterpret_cast<std::uintptr_t>(g_exe) + g_b->routine[r].rva : 0; }

    struct GStr { const char* p; std::uint64_t n; };    // libstdc++ std::string: data pointer, length

    std::uintptr_t Physics(std::uintptr_t s) {
        std::uintptr_t holder = 0, sys = 0;
        if (!Rd(s + g_b->bodies + 0x28, holder) || !holder || !Rd(holder + 0x38, sys)) return 0;
        return sys;
    }
    // the Jolt body of an id (its manager: { count, capacity, Body** }, see Build::bodyMgr; odd pointer = free slot)
    std::uintptr_t Body(std::uintptr_t phys, std::uint32_t id) {
        std::uintptr_t bm = 0, arr = 0, b = 0; std::uint64_t n = 0; std::uint32_t got = 0;
        if (!phys || !Rd(phys + g_b->bodyMgr, bm) || !bm) return 0;
        if (g_b->bodyMgrLock && (!Rd(bm + 8, bm) || !bm)) return 0;
        if (!Rd(bm, n) || !Rd(bm + 0x10, arr) || !arr) return 0;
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
        std::uintptr_t a = begin + i * g_b->rockSize;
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
    using RemoveFn = void (*)(std::uintptr_t site, std::uint64_t index);

    // fires the shot with gravel_share at 1 for its length, and puts the site's own value back whatever happens.
    // 0: done, 1: the game faulted, 2: the share could not be set
    int FireShot(std::uintptr_t s, std::uintptr_t fn, const double* where, const std::uint8_t* params) {
        float old = 0;
        const std::uintptr_t share = s + g_b->gravelShare;
        if (!Rd(share, old) || !Wr(share, 1.0f)) return 2;
        int rc = 0;
        __try { reinterpret_cast<ShotFn>(fn)(s, where, params); }
        __except (EXCEPTION_EXECUTE_HANDLER) { rc = 1; }
        Wr(share, old);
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
    bool CallRemove(std::uintptr_t fn, std::uintptr_t s, std::uint64_t index) {
        __try { reinterpret_cast<RemoveFn>(fn)(s, index); return true; }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }
    // a rock with this body is (still) in the site's list
    bool RockThere(std::uintptr_t s, std::uint32_t body) {
        std::uintptr_t begin; std::size_t cnt;
        if (!VectorOf(s + g_b->rocks, g_b->rockSize, 200000, begin, cnt)) return false;
        for (std::size_t i = 0; i < cnt; ++i) {
            std::int32_t b = -1;
            if (Rd(begin + i * g_b->rockSize + rBody, b) && std::uint32_t(b) == body) return true;
        }
        return false;
    }

    std::uintptr_t ContainerLoad(std::uintptr_t s, int c) {
        std::uintptr_t begin = 0; std::size_t n = 0;
        if (c < 0 || !VectorOf(s + g_b->containers, g_b->containerSize, 100000, begin, n) || std::size_t(c) >= n) return 0;
        return begin + std::uintptr_t(c) * g_b->containerSize + g_b->containerLoad;
    }
    // a bed's cells, and the ground one covers (m2); false when this build's loads are not known or it reads wrong
    struct LoadView { std::uintptr_t cells = 0; std::size_t n = 0; double area = 0; };
    bool ViewLoad(std::uintptr_t s, const Bed& b, LoadView& v) {
        if (!g_b->matHard) return false;
        const std::uintptr_t load = ContainerLoad(s, b.container);
        std::int32_t nx = 0, nz = 0; float dx = 0, dz = 0;
        if (!load || !Rd(load + lNx, nx) || !Rd(load + lNz, nz) || !Rd(load + lDx, dx) || !Rd(load + lDz, dz)) return false;
        if (nx <= 0 || nz <= 0 || nx > 256 || nz > 256 || !(dx > 0) || !(dz > 0) || dx > 5 || dz > 5) return false;
        if (!VectorOf(load + lCells, cellSize, 65536, v.cells, v.n) || v.n != std::size_t(nx) * std::size_t(nz)) return false;
        v.area = double(dx) * double(dz);
        return true;
    }
    struct Cell { std::uint32_t mats = 0; float thick[4] = {}; };
    bool ReadCell(const LoadView& v, std::size_t i, Cell& c) {
        const std::uintptr_t a = v.cells + i * cellSize;
        return Rd(a + cMats, c.mats) && CopyIn(a + cThick, c.thick, sizeof c.thick);
    }
    // a layer that holds something: its thickness is a sane positive number
    bool Laid(float t) { return t > 0 && t < 50; }
    // the hard materials, one bit each (a cell names a material in 5 bits, so there are at most 32)
    std::uint32_t HardMask(std::uintptr_t s) {
        std::uint32_t m = 0;
        for (int i = 0, n = MaterialCount(s); i < n && i < 32; ++i) if (MaterialHard(s, i)) m |= 1u << i;
        return m;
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

const char* Builds() {
    static char list[96] = "";
    if (!list[0])
        for (const auto& b : kBuilds) { if (list[0]) strcat(list, ", "); strcat(list, b.id); }
    return list;
}

namespace {
    // checks every routine of a build; how many differ, their names in list
    int Check(const Build& b, char* list, std::size_t n) {
        int bad = 0;
        if (n) list[0] = 0;
        for (int r = 0; r < R_COUNT; ++r) {
            std::uint8_t now[16];
            if (!b.routine[r].rva) { g_ok[r] = false; continue; }   // not known on this build: not a difference
            g_ok[r] = CopyIn(reinterpret_cast<std::uintptr_t>(g_exe) + b.routine[r].rva, now, sizeof now) &&
                      !memcmp(now, b.routine[r].head, sizeof now);
            if (g_ok[r]) continue;
            ++bad;
            if (strlen(list) + strlen(kRoutineNames[r]) + 3 < n) { if (list[0]) strcat(list, ", "); strcat(list, kRoutineNames[r]); }
        }
        return bad;
    }
}

bool Init(const std::uint8_t* exe, const char* id) {
    g_exe = exe;
    g_ready = false;
    char list[96] = "";
    if (id && id[0]) {
        const Build* b = nullptr;
        for (const auto& k : kBuilds) if (!strcmp(k.id, id)) b = &k;
        if (!b) { snprintf(g_status, sizeof g_status, "game build %s is not one this knows (%s): everything stays off", id, Builds()); return false; }
        g_b = b;
        int bad = Check(*b, list, sizeof list);
        g_ready = bad == 0;
        if (!g_ready) {
            snprintf(g_status, sizeof g_status, "build %s, but %d routine(s) differ (%s): everything stays off", b->id, bad, list);
            return false;
        }
    } else {
        // the loader did not say (API before 3): the build whose routines are all where its column says
        for (const auto& k : kBuilds) {
            g_b = &k;
            if (!Check(k, list, sizeof list)) { g_ready = true; break; }
        }
        if (!g_ready) {
            snprintf(g_status, sizeof g_status, "the game's code is none of the builds this knows (%s): everything stays off", Builds());
            return false;
        }
    }
    int known = 0;
    for (const auto& c : g_b->routine) known += c.rva != 0;
    snprintf(g_status, sizeof g_status, "build %s: all %d game routines where expected", g_b->id, known);
    return true;
}
void UseSession(SessionFn fn) { g_session = fn; }
bool Ready() { return g_ready; }
const char* Status() { return g_status; }

// ---- the site
bool SiteOk(std::uintptr_t s) {
    std::uintptr_t b; std::size_t n;
    return s && VectorOf(s + g_b->machines, 8, 4096, b, n) && n > 0;
}
bool Guest(std::uintptr_t s) {
    if (g_session) { int p = 0; return g_session(&p) && p != 0; }
    std::uint8_t net = 0; std::int32_t me = 0;
    return Rd(s + g_b->networked, net) && Rd(s + g_b->localPlayer, me) && net && me != 0;
}
bool Networked(std::uintptr_t s) {
    if (g_session) return g_session(nullptr) != 0;
    std::uint8_t net = 0;
    return Rd(s + g_b->networked, net) && net;
}
std::size_t MachineCount(std::uintptr_t s) {
    std::uintptr_t b; std::size_t n;
    return VectorOf(s + g_b->machines, 8, 4096, b, n) ? n : 0;
}
std::uintptr_t Machine(std::uintptr_t s, std::size_t i) {
    std::uintptr_t b, m = 0; std::size_t n;
    if (!VectorOf(s + g_b->machines, 8, 4096, b, n) || i >= n || !Rd(b + i * 8, m)) return 0;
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
    __try { (*reinterpret_cast<PosFn**>(m))[g_b->vtPosition](v, m); return true; }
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
    const std::uint32_t vt = VtableRva(m);
    if (vt && vt == g_b->vtWalker) return true;
    char name[48];
    return MachineName(m, name, sizeof name) && !strncmp(name, "walker", 6);   // "walker", "walker_7"
}

int MaterialCount(std::uintptr_t s) {
    std::uintptr_t b; std::size_t n;
    return VectorOf(s + g_b->materials, g_b->materialSize, 64, b, n) ? int(n) : 0;
}
bool MaterialName(std::uintptr_t s, int i, char* out, std::size_t n) {
    std::uintptr_t b; std::size_t cnt;
    GStr g{};
    if (!n || i < 0 || !VectorOf(s + g_b->materials, g_b->materialSize, 64, b, cnt) || std::size_t(i) >= cnt) return false;
    if (!Rd(b + std::uintptr_t(i) * g_b->materialSize, g) || !g.p || !g.n || g.n > 40) return false;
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
bool MaterialHard(std::uintptr_t s, int i) {
    std::uintptr_t b; std::size_t cnt; std::uint8_t hard = 0;
    if (!g_b->matHard || i < 0 || !VectorOf(s + g_b->materials, g_b->materialSize, 64, b, cnt) || std::size_t(i) >= cnt) return false;
    return Rd(b + std::uintptr_t(i) * g_b->materialSize + g_b->matHard, hard) && hard == 1;   // a bool: 0 or 1
}
int MaterialFines(std::uintptr_t s, int i) {
    std::uintptr_t b; std::size_t cnt; std::int32_t f = -1;
    if (!MaterialHard(s, i) || !VectorOf(s + g_b->materials, g_b->materialSize, 64, b, cnt)) return -1;
    if (Rd(b + std::uintptr_t(i) * g_b->materialSize + g_b->matFines, f) && f >= 0 && std::size_t(f) < cnt && f != i && !MaterialHard(s, f))
        return f;
    f = MaterialIndex(s, "gravel");                              // a hard material that names no fines of its own
    return f >= 0 && !MaterialHard(s, f) ? f : -1;
}

// ---- rocks
std::size_t RockCount(std::uintptr_t s) {
    std::uintptr_t b; std::size_t n;
    return VectorOf(s + g_b->rocks, g_b->rockSize, 200000, b, n) ? n : 0;
}
int RocksNear(std::uintptr_t s, const V3& c, double r, bool bedded, Rock* out, int max, int* total, RockTally* tally) {
    if (total) *total = 0;
    if (tally) *tally = {};
    std::uintptr_t begin; std::size_t n;
    std::uintptr_t phys = Physics(s);
    if (!phys || !VectorOf(s + g_b->rocks, g_b->rockSize, 200000, begin, n)) return 0;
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
    if (!VectorOf(s + g_b->rocks, g_b->rockSize, 200000, begin, cnt) || r.index >= cnt ||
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
    if (RockThere(s, r.body)) {
        snprintf(err, n, "the shot left rock %u whole (reach %.2f m, %s)", r.body, reach,
                 now.moving ? "moving" : now.emerged ? "out of the ground" : "in the ground");
        return false;
    }
    snprintf(err, n, "rock %u (%.2f m3, %s) shot with reach %.2f m", r.body, now.volume,
             now.moving ? "moving" : now.emerged ? "out of the ground" : "in the ground", reach);
    return true;
}

bool CanRemoveRocks() { return Fn(R_REMOVE) != 0; }

int MovingRocksNear(std::uintptr_t s, const V3* c, int nc, double r, Rock* out, int max) {
    std::uintptr_t begin; std::size_t n;
    const std::uintptr_t phys = Physics(s);
    if (!phys || nc <= 0 || !VectorOf(s + g_b->rocks, g_b->rockSize, 200000, begin, n)) return 0;
    const double r2 = r * r;
    int got = 0;
    for (std::size_t i = n; i-- > 0 && got < max;) {
        // nearly every rock of a site lies still: ask that first, it is one byte
        std::uint8_t dyn = 0;
        if (!Rd(begin + i * g_b->rockSize + rDynamic, dyn) || !dyn) continue;
        Rock k;
        if (!ReadRock(phys, begin, i, k)) continue;
        for (int j = 0; j < nc; ++j)
            if (Dist2(k.pos, c[j]) <= r2) { out[got++] = k; break; }
    }
    return got;
}

// ---- blasts
bool CanSeeBlasts() { return g_ready && g_b->bores != 0; }
int SiteTick(std::uintptr_t s) {
    std::int32_t t = -1;
    return g_b->tick && Rd(s + g_b->tick, t) && t >= 0 ? t : -1;
}
float BlastRadius(std::uintptr_t s) {
    float r = 0;
    return g_b->blastRadius && Rd(s + g_b->blastRadius, r) && r >= 1 && r <= 40 ? r : 8.0f;
}
int ChargedHoles(std::uintptr_t s, Shot* out, int max, int* holes) {
    std::uintptr_t b; std::size_t n;
    if (holes) *holes = -1;
    if (!g_b->bores || !VectorOf(s + g_b->bores, g_b->boreSize, 4096, b, n)) return 0;
    if (holes) *holes = int(n);
    int got = 0;
    for (std::size_t i = 0; i < n && got < max; ++i) {
        const std::uintptr_t a = b + i * g_b->boreSize;
        std::uint8_t charged = 0; std::int32_t t = -1; double p[3];
        if (!Rd(a + oCharged, charged) || !charged || !Rd(a + oFire, t) || !CopyIn(a + oPos, p, sizeof p)) continue;
        if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) continue;
        out[got].at = { p[0], p[1], p[2] };
        out[got].tick = t < 0 ? -1 : t;
        ++got;
    }
    return got;
}

bool RemoveRock(std::uintptr_t s, const Rock& r, char* err, std::size_t n) {
    const std::uintptr_t fn = Fn(R_REMOVE);
    if (!fn) { snprintf(err, n, "the game's rock removal is not known on this build"); return false; }
    // the game tells the other players about a rock shot; nothing says it tells them about a rock taken out like this
    if (Networked(s)) { snprintf(err, n, "not in a game with others (the removal may not reach their games)"); return false; }
    // the rock must still be the same rock (the list moves as rocks come and go)
    std::uintptr_t begin; std::size_t cnt;
    const std::uintptr_t phys = Physics(s);
    Rock now;
    if (!VectorOf(s + g_b->rocks, g_b->rockSize, 200000, begin, cnt) || r.index >= cnt ||
        !ReadRock(phys, begin, r.index, now) || now.body != r.body) {
        snprintf(err, n, "rock %u is no longer there", r.body);
        return false;
    }
    // only a rock out of the ground: one still bedded is part of the ground around it, and the game never takes
    // such a rock out without also remaking that ground
    if (!OutOfGround(now)) { snprintf(err, n, "rock %u is still in the ground", r.body); return false; }
    // the game's own "this rock is gone", as for a rock that rolls off the map: it takes the rock's volume off the
    // site's tallies, lets go of whatever holds it, drops chains hooked to it, removes its body and its list entry
    if (!CallRemove(fn, s, now.index)) { snprintf(err, n, "the game faulted taking rock %u out", r.body); return false; }
    if (RockThere(s, r.body)) { snprintf(err, n, "rock %u is still on the site's list", r.body); return false; }
    snprintf(err, n, "rock %u (%.2f m3, %s) taken out of the site", r.body, now.volume, now.moving ? "moving" : "lying still");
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
namespace {
    bool InExe(std::uintptr_t a) {
        const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(g_exe);
        std::int32_t pe = 0; std::uint32_t size = 0;
        if (!base || !Rd(base + 0x3C, pe) || !Rd(base + std::uintptr_t(pe) + 0x50, size)) return false;   // SizeOfImage
        return a >= base && a < base + size;
    }
    bool BedInfoCall(std::uintptr_t fn, std::uintptr_t m, std::uint8_t* out) {
        using InfoFn = void* (*)(void* out, std::uintptr_t machine);
        __try { reinterpret_cast<InfoFn>(fn)(out, m); return true; }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }
    // the machine's own bed info (from 5c25): 1 a bed, its container in c; 0 none; -1 this build has none to ask
    int BedInfo(std::uintptr_t m, int& c) {
        if (!g_b->vtBedInfo) return -1;
        std::uintptr_t vt = 0, fn = 0;
        if (!Rd(m, vt) || !InExe(vt) || !Rd(vt + g_b->vtBedInfo, fn) || !InExe(fn)) return -1;
        if (fn == reinterpret_cast<std::uintptr_t>(g_exe) + g_b->bedInfoNone) return 0;   // the Machine default: no bed
        alignas(32) std::uint8_t out[0x140] = {};
        if (!BedInfoCall(fn, m, out)) return -1;
        if (!out[0x100]) return 0;
        memcpy(&c, out, sizeof c);
        return 1;
    }
}

bool BedOf(std::uintptr_t m, Bed& b) {
    const std::uint32_t vt = VtableRva(m);
    if (!b.machine) b.machine = m;
    if (!vt) return false;
    if (vt == g_b->vtHooklift) {
        std::uintptr_t box = 0;
        if (!Rd(m + g_b->hookBox, box) || !box || box == m) return false;   // a hook truck with nothing on its hook
        return BedOf(box, b);
    }
    if (vt == g_b->vtTipper) {
        b.box = m; b.kind = BedKind::Tipper;
        b.fillable = Rd(m + g_b->tipContainer, b.container) && b.container >= 0;
        return true;
    }
    if (g_b->vtTrailer && vt == g_b->vtTrailer) {
        b.box = m; b.kind = BedKind::Trailer;
        Rd(m + g_b->trailerContainer, b.container);
        b.fillable = false;                                        // no fill of the game's found for trailers yet
        return true;
    }
    int c = -1;
    switch (BedInfo(m, c)) {
    case 1:                                                        // the hauler, or any machine whose bed info has one
        b.box = m; b.kind = vt == g_b->vtHauler ? BedKind::Hauler : BedKind::Bed;
        b.container = c; b.fillable = c >= 0;
        return true;
    case 0:
        if (vt != g_b->vtHauler) return false;
        b.box = m; b.kind = BedKind::Hauler; b.fillable = false;   // a hauler whose bed is not built (yet)
        return true;
    }
    if (vt == g_b->vtHauler) {
        b.box = m; b.kind = BedKind::Hauler;
        b.fillable = Rd(m + g_b->haulerContainer, b.container) && b.container >= 0;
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
    const std::uintptr_t fn = b.kind == BedKind::Hauler || b.kind == BedKind::Bed ? Fn(R_FILL_HAULER)
                            : b.kind == BedKind::Tipper ? Fn(R_FILL_TIPPER) : 0;
    if (!b.fillable || !fn) { snprintf(err, n, "the game has no fill for a %s", BedName(b.kind)); return -1; }
    // the fill is the one a site file's fill_m3 uses when a site is built: nothing says it reaches the other players
    if (Networked(s)) { snprintf(err, n, "not in a game with others (the fill may not reach their games)"); return -1; }
    if (material < 0 || material >= MaterialCount(s)) { snprintf(err, n, "no material %d", material); return -1; }
    // a hard material is solid rock: the fill lays it all the same, and it then lies in the bed and never tips
    if (MaterialHard(s, material)) { snprintf(err, n, "that material is solid rock, which would never tip out again"); return -1; }
    if (!(m3 > 0) || m3 > 60) { snprintf(err, n, "%.1f m3 is not a load", m3); return -1; }
    if (!ContainerLoad(s, b.container)) { snprintf(err, n, "container %d is not on the site's list", b.container); return -1; }
    const double before = Aboard(s, b);
    if (!CallFill(fn, s, b.box, material, m3)) { snprintf(err, n, "the game faulted in the %s fill", BedName(b.kind)); return -1; }
    const double after = Aboard(s, b);
    const double laid = before >= 0 && after >= 0 ? after - before : 0;
    snprintf(err, n, "%.2f m3 laid in the %s (container %d), %.2f -> %.2f m3 aboard", laid, BedName(b.kind), b.container, before, after);
    return laid;
}

bool SolidAboard(std::uintptr_t s, const Bed& b, SolidLoad& out) {
    out = {};
    LoadView v;
    if (!ViewLoad(s, b, v)) return false;
    const std::uint32_t hard = HardMask(s);
    if (!hard) return true;
    double by[32] = {};
    for (std::size_t i = 0; i < v.n; ++i) {
        Cell c;
        if (!ReadCell(v, i, c)) return false;
        for (int k = 0; k < 4; ++k) {
            const int id = int((c.mats >> (8 * k)) & 0x1F);
            if (Laid(c.thick[k]) && (hard >> id & 1)) by[id] += double(c.thick[k]) * v.area;
        }
    }
    for (int id = 0; id < 32; ++id) {
        out.m3 += by[id];
        if (by[id] > 0 && (out.material < 0 || by[id] > by[out.material])) out.material = id;
    }
    if (out.material >= 0) out.fines = MaterialFines(s, out.material);
    return true;
}

double LoosenBed(std::uintptr_t s, const Bed& b, char* err, std::size_t n) {
    // as with the fill: nothing says a change made here reaches the other players' games
    if (Networked(s)) { snprintf(err, n, "not in a game with others (the change may not reach their games)"); return -1; }
    LoadView v;
    if (!ViewLoad(s, b, v)) { snprintf(err, n, "a bed's load is not known on this game build, or this one reads wrong"); return -1; }
    const std::uint32_t hard = HardMask(s);
    int fines[32];
    for (int id = 0; id < 32; ++id) fines[id] = (hard >> id & 1) ? MaterialFines(s, id) : -1;
    double moved[32] = {}, left = 0;
    for (std::size_t i = 0; i < v.n; ++i) {
        Cell c;
        if (!ReadCell(v, i, c)) { snprintf(err, n, "cell %zu of the load could not be read", i); return -1; }
        std::uint32_t mats = c.mats;
        for (int k = 0; k < 4; ++k) {
            const int id = int((c.mats >> (8 * k)) & 0x1F);
            if (!Laid(c.thick[k]) || !(hard >> id & 1)) continue;
            const double m3 = double(c.thick[k]) * v.area;
            if (fines[id] < 0) { left += m3; continue; }
            // only the layer's material changes: the cell's other bits, its thicknesses and its packing stay
            mats = (mats & ~(0x1Fu << (8 * k))) | (std::uint32_t(fines[id]) << (8 * k));
            moved[id] += m3;
        }
        if (mats != c.mats && !Wr(v.cells + i * cellSize + cMats, mats)) { snprintf(err, n, "cell %zu of the load could not be written", i); return -1; }
    }
    // the site's books: what was a hard material's volume is now its fines' (the game does the same when it folds
    // a thin layer into the one under it)
    std::uintptr_t led = 0; std::size_t ln = 0;
    const bool books = g_b->ledger && VectorOf(s + g_b->ledger, 8, 64, led, ln) && led;
    double total = 0;
    for (int id = 0; id < 32; ++id) {
        if (!(moved[id] > 0)) continue;
        total += moved[id];
        double a = 0, f = 0;
        if (books && std::size_t(id) < ln && std::size_t(fines[id]) < ln && Rd(led + id * 8, a) && Rd(led + fines[id] * 8, f)) {
            Wr(led + id * 8, a - moved[id]);
            Wr(led + fines[id] * 8, f + moved[id]);
        }
    }
    if (left > 0.005) snprintf(err, n, "%.2f m3 made loose in the %s (container %d); %.2f m3 has no loose material to become",
                               total, BedName(b.kind), b.container, left);
    else snprintf(err, n, "%.2f m3 made loose in the %s (container %d)", total, BedName(b.kind), b.container);
    return total;
}
}  // namespace game
