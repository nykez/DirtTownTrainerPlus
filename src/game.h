// Everything Dirt Town Casual knows about Dirt Town, one column per game build (game.cpp, kBuilds):
//   25c710534b58   0.2.0, Steam public from 2026-12-13
//   5c25db8fe242   0.2.0, Steam public and staging 2026-12-10 .. 2026-12-13
//   9b728dc85f75   0.1.0, Steam public 2026-12-07 .. 2026-12-10
//
// The site ("s" below) is the object the Mod Loader hands to the tick and frame events; the Dirt Town Trainer calls
// it the session. Every address here was found by reading dirttown.exe and is checked before it is used: each game
// routine's first 16 bytes must be what the build has (game.cpp), else everything stays off.
//
// Where the numbers come from (9b728 addresses; game.cpp has each build's):
//   rocks     the game's "needle: rock ..." log line (dirttown.exe+0x10E4500) prints each rock's fields;
//             the crusher's jaw (+0xDD4860) breaks a rock with a "rock shot" through +0xD13890
//   beds      the Mod Loader's src/kit_stable.cpp (its fill test helper uses the game's own bed fill, +0x19D0C00)
//   bodies    the Mod Loader's src/kit_stable.cpp (Jolt, double precision)
// and for the later builds the same routines found again by their log lines and code, the site's fields by the code
// that reads them (and the Dirt Town Trainer and Mod Loader tables for the ones they share).
//   removal   from 25c7: the game's own "this rock is gone" (site, index), +0x121DEC0 there. The same steps stand
//             under its "rock leaves the world" log line; the game's remove-by-id (+0xCD9AA0) ends in it
#pragma once
#include <cstdint>
#include <cstddef>

namespace game {
    // ---- the build
    const char* Builds();                    // the builds this knows, for messages
    // picks the column of build `id` (the loader's game_id; null or "": the column whose routines all match) and
    // checks every routine once; false: not a build this knows, or its code differs (all off)
    bool Init(const std::uint8_t* exe, const char* id);
    bool Ready();                            // Init succeeded
    const char* Status();                    // what Init found, for the sheet and the log
    // the loader's Session (API 5, loader 2.3.1): in a game with others, and this game's player number (0: the host).
    // When given, Guest and Networked ask it instead of reading the site.
    using SessionFn = int (*)(int* player);
    void UseSession(SessionFn fn);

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
    bool Networked(std::uintptr_t s);        // a game with other players (host or guest)
    std::size_t MachineCount(std::uintptr_t s);
    std::uintptr_t Machine(std::uintptr_t s, std::size_t i);
    bool MachineName(std::uintptr_t m, char* out, std::size_t n);
    bool MachinePos(std::uintptr_t m, V3& p);
    std::uint32_t VtableRva(std::uintptr_t m);   // the machine's class, as an offset into dirttown.exe
    bool IsWalker(std::uintptr_t m);             // a player on foot (the game counts walkers as machines)

    // the site's materials (materials.toml, in the game's order)
    int MaterialCount(std::uintptr_t s);
    bool MaterialName(std::uintptr_t s, int i, char* out, std::size_t n);
    int MaterialIndex(std::uintptr_t s, const char* name);       // -1: none of that name
    // A material marked hard in materials.toml (rock, quartz ...) is solid: the ground's bedrock and the stuff of
    // rocks. The game's fill lays it in a bed like any other, but it never flows, so it cannot be tipped out.
    // Its fines are the loose material it breaks to (quartz: quartz_gravel). Both false / -1 on a build whose
    // material table was not looked at (before 25c7)
    bool MaterialHard(std::uintptr_t s, int i);
    int MaterialFines(std::uintptr_t s, int i);                  // of a hard material; -1: none, or not hard

    // ---- rocks
    // The game keeps a rock "dynamic" only while it moves: one that has lain still for rock.toml [rock] park_after
    // (3 s) is parked, static again. So what tells a broken rock from one still in the ground is "emerged": out of
    // the ground (blasted, broken, dug out), parked or not.
    struct Rock {
        std::size_t index = 0;               // in the site's rock list (it changes as rocks come and go)
        std::uint32_t body = 0;              // its Jolt body id
        V3 pos;
        float half[3] = {};                  // half extents, metres
        double volume = 0;                   // m3
        int material = -1;
        bool moving = false;                 // dynamic now
        bool emerged = false;                // out of the ground
    };
    struct RockTally { int moving = 0, out = 0, bedded = 0; };   // within the radius: moving, out (parked), in the ground
    // rocks within r of c, nearest first: out of the ground (moving or parked), and with `bedded` the ones still in it.
    // Returns how many went into out (at most max); *total gets how many there are in all; *tally counts each kind.
    int RocksNear(std::uintptr_t s, const V3& c, double r, bool bedded, Rock* out, int max, int* total, RockTally* tally);
    std::size_t RockCount(std::uintptr_t s);
    // turns one rock into gravel with the game's own rock shot (main thread only). false: not done, why in err
    bool RockToGravel(std::uintptr_t s, const Rock& r, char* err, std::size_t n);
    // takes one rock that is out of the ground off the site whole, with the game's own removal (main thread only):
    // the rock and its volume are gone, nothing is laid in its place. Not in a game with others, and only on a
    // build whose removal this knows (CanRemoveRocks). false: not done, why in err
    bool CanRemoveRocks();
    bool RemoveRock(std::uintptr_t s, const Rock& r, char* err, std::size_t n);
    // the moving rocks within r of any of the nc centres, in one pass over the site's rocks, the highest list
    // number first (so taking them out in that order leaves the others' numbers as they are)
    int MovingRocksNear(std::uintptr_t s, const V3* c, int nc, double r, Rock* out, int max);

    // ---- blasts
    // The site keeps its drilled holes. Pressing the detonator writes each charged one the tick it goes off at
    // (one after the other, rock.toml's delay apart); the site's tick fires those whose tick has come and the
    // hole is gone from the list. The first charge goes off in the very tick the detonator is pressed, before a
    // mod's tick sees it marked: so a blast is a charged hole that is there one tick and not the next.
    // Game build 25c710534b58 only (CanSeeBlasts)
    struct Shot { V3 at; int tick = -1; };   // a charged hole: its collar, and the tick it goes off at (-1: not fired yet)
    bool CanSeeBlasts();
    int SiteTick(std::uintptr_t s);          // the site's tick counter; -1 unknown
    // the charged holes; *holes (may be null) gets how many holes the site has in all, -1 when they cannot be read
    int ChargedHoles(std::uintptr_t s, Shot* out, int max, int* holes);
    float BlastRadius(std::uintptr_t s);     // rock.toml [blast] radius, metres (8 when it cannot be read)

    // ---- beds (what carries loose material)
    // The game fills a bed itself when a site file says fill_m3: dirttown.exe+0x118EF70 for a hauler,
    // +0x118F470 for a hook truck's tipper box, both (site, machine, material, m3). They lay the grains, wake the
    // bed's bodies, add to the site's tonnage and write a line in the game's log. They fill only a bed of yours.
    // From 5c25 a machine tells its bed itself (a virtual "bed info": the hauler's, and the beds of the game's own
    // format-2 mod machines), and the hauler fill fills any machine that has one: Bed is such a machine.
    enum class BedKind { None, Hauler, Tipper, Trailer, Bed };
    struct Bed {
        std::uintptr_t machine = 0;          // what you pointed at
        std::uintptr_t box = 0;              // what holds the load (a hook truck's box is its own machine)
        int container = -1;                  // the site's container number
        BedKind kind = BedKind::None;
        bool fillable = false;               // the game has a fill for this kind
    };
    const char* BedName(BedKind k);
    bool BedOf(std::uintptr_t m, Bed& b);    // false: this machine has no bed this knows
    double Aboard(std::uintptr_t s, const Bed& b);                     // m3 in it now, -1 unknown
    // lays m3 of the material in the bed with the game's own fill (main thread only); m3 laid, -1 on failure (err).
    // A hard material is refused: it would lie there for good
    double FillBed(std::uintptr_t s, const Bed& b, int material, double m3, char* err, std::size_t n);
    // hard material lying in a bed (an older version of this mod filled beds with it): how much, the material there is
    // most of, and what that one breaks to. false: this build's loads are not known, or the bed reads wrong
    struct SolidLoad { double m3 = 0; int material = -1; int fines = -1; };
    bool SolidAboard(std::uintptr_t s, const Bed& b, SolidLoad& out);
    // turns every hard layer in the bed into its fines, where it lies: only the layers' material numbers change
    // (and the site's volume of each), nothing is laid or taken (main thread only, not in a game with others).
    // m3 made loose, -1 on failure; what happened in err either way
    double LoosenBed(std::uintptr_t s, const Bed& b, char* err, std::size_t n);
}
