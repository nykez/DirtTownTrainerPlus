// Everything Trainer Plus knows about Dirt Town 0.1.0 build 9b728dc85f75 (Steam public, 2026-12-08).
//
// The site ("s" below) is the object the Mod Loader hands to the tick and frame events; the Dirt Town Trainer calls
// it the session. Every address here was found by reading dirttown.exe and is checked before it is used: each game
// routine's first 16 bytes must be what this build has (game.cpp, kRoutines), else that feature stays off.
//
// Where the numbers come from:
//   rocks     the game's "needle: rock ..." log line (dirttown.exe+0x10E4500) prints each rock's fields;
//             the crusher's jaw (+0xDD4860) breaks a rock with a "rock shot" through +0xD13890
//   beds      the Mod Loader's src/kit_stable.cpp (its fill test helper uses the game's own bed fill, +0x19D0C00)
//   bodies    the Mod Loader's src/kit_stable.cpp (Jolt, double precision)
#pragma once
#include <cstdint>
#include <cstddef>

namespace game {
    // ---- the build
    constexpr const char* kBuild = "9b728dc85f75";
    bool Init(const std::uint8_t* exe);      // checks every routine once; false: this is not the build (all off)
    bool Ready();                            // Init succeeded
    const char* Status();                    // what Init found, for the sheet and the log

    // ---- guarded memory
    bool CopyIn(std::uintptr_t addr, void* dst, std::size_t n);
    bool CopyOut(std::uintptr_t addr, const void* src, std::size_t n);
    template <class T> bool Rd(std::uintptr_t addr, T& v) { return addr && CopyIn(addr, &v, sizeof v); }
    template <class T> bool Wr(std::uintptr_t addr, const T& v) { return addr && CopyOut(addr, &v, sizeof v); }

    struct V3 { double x = 0, y = 0, z = 0; };
    inline double Dist2(const V3& a, const V3& b) {
        double dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return dx * dx + dy * dy + dz * dz;
    }

    // ---- the site
    bool SiteOk(std::uintptr_t s);           // its machine list looks like one (a site is loaded)
    bool Guest(std::uintptr_t s);            // in someone else's game: the host decides, so nothing is changed
    std::size_t MachineCount(std::uintptr_t s);
    std::uintptr_t Machine(std::uintptr_t s, std::size_t i);
    bool MachineName(std::uintptr_t m, char* out, std::size_t n);
    bool MachinePos(std::uintptr_t m, V3& p);
    std::uint32_t VtableRva(std::uintptr_t m);   // the machine's class, as an offset into dirttown.exe

    // the site's materials (materials.toml, in the game's order)
    int MaterialCount(std::uintptr_t s);
    bool MaterialName(std::uintptr_t s, int i, char* out, std::size_t n);
    int MaterialIndex(std::uintptr_t s, const char* name);       // -1: none of that name

    // ---- rocks
    struct Rock {
        std::size_t index = 0;               // in the site's rock list (it changes as rocks come and go)
        std::uint32_t body = 0;              // its Jolt body id
        V3 pos;
        float half[3] = {};                  // half extents, metres
        double volume = 0;                   // m3
        int material = -1;
    };
    // loose rocks (the game's "dynamic" ones: broken out, blasted, dug up) within r of c, nearest first.
    // Returns how many went into out (at most max); *total gets how many there are in all.
    int LooseRocksNear(std::uintptr_t s, const V3& c, double r, Rock* out, int max, int* total);
    std::size_t RockCount(std::uintptr_t s);
    // turns one rock into gravel with the game's own rock shot (main thread only). false: not done, why in err
    bool RockToGravel(std::uintptr_t s, const Rock& r, char* err, std::size_t n);

    // ---- beds (what carries loose material)
    struct Bed {
        std::uintptr_t machine = 0;          // what you pointed at
        std::uintptr_t box = 0;              // what holds the load (a hook truck's box is its own machine)
        int container = -1;                  // the site's container number
        float floor = 0, top = 0;
        std::uint32_t wake = 0;              // a body to wake after a fill (trailers), 0 none
        const char* kind = "";               // "tipper box", "trailer"
        bool fillable = false;               // floor and top known: the fill can be called
    };
    bool BedOf(std::uintptr_t m, Bed& b);    // false: this machine has no bed this knows
    double Aboard(std::uintptr_t s, const Bed& b);                     // m3 in it now, -1 unknown
    // lays m3 of the material in the bed, the game's own way (main thread only); m3 laid, -1 on failure (err)
    double FillBed(std::uintptr_t s, const Bed& b, int material, double m3, char* err, std::size_t n);
}
