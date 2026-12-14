// Trainer Plus: a code mod for the Dirt Town Mod Loader (2.0 or newer), next to the Dirt Town Trainer.
//
//   Rocks to gravel   every rock out of the ground within a radius of you is broken by the game's own rock shot (the
//                     one the crusher's jaw fires) with the blast's gravel share at 1, so it comes apart as gravel;
//                     or, with "Destroy" picked, taken off the site whole by the game's own rock removal
//   Fill a bed        the bed you drive (or the nearest one) gets a load of any material, by the game's own fill
//
// Threads: game code runs only in the tick event (the game's main thread). The sheet is drawn in the frame event: it
// reads a snapshot the tick makes and hands requests back to it.
#include "paper.h"
#include "game.h"
#include <windows.h>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
const char* const MOD = "trainer_plus";
const MLApi* ml = nullptr;
bool g_ok = false;                                         // bound, the build checked

// ---- settings (mod_configs\trainer_plus.ini)
float SettingF(const char* name, float def, float lo, float hi) {
    char t[64] = "";
    if (ml->Setting(MOD, name, t, sizeof t) <= 0) return def;
    char* end = nullptr; double v = strtod(t, &end);
    if (end == t || !std::isfinite(v)) return def;
    return v < lo ? lo : v > hi ? hi : float(v);
}
bool SettingB(const char* name, bool def) {
    char t[16] = "";
    if (ml->Setting(MOD, name, t, sizeof t) <= 0) return def;
    return !_stricmp(t, "true") || !strcmp(t, "1") || !_stricmp(t, "yes") || !_stricmp(t, "on");
}
void SaveF(const char* name, float v, const char* fmt) {
    char t[32]; snprintf(t, sizeof t, fmt, v);
    ml->SetSetting(MOD, name, t);
}

// ---- what the sheet asks for (written on the drawing thread, taken on the main thread)
struct Ask {
    float radius = 15; int maxRocks = 40; bool bedded = false;
    bool destroy = false;                                    // rocks out of the ground are taken out whole, not broken
    char material[40] = "gravel"; float m3 = 6;
};
bool Same(const Ask& a, const Ask& b) {
    return a.radius == b.radius && a.maxRocks == b.maxRocks && a.bedded == b.bedded && a.destroy == b.destroy &&
           a.m3 == b.m3 && !strcmp(a.material, b.material);
}
SRWLOCK g_askLock = SRWLOCK_INIT;
Ask g_ask;
std::atomic<bool> g_wantGravel{ false }, g_wantFill{ false }, g_open{ false };

// ---- what the sheet shows (written on the main thread)
struct Snap {
    bool site = false, guest = false, net = false, pos = false;
    bool canDestroy = false;                                 // this build's rock removal is known
    game::RockTally around;                                  // rocks within the radius, by kind
    int rocks = 0;
    // the bed the fill would go to
    bool bed = false, fillable = false;
    char bedName[48] = "", bedKind[24] = "";
    double aboard = -1;
    char seatName[48] = "";                                // the machine you sit in when it has no bed this knows
    unsigned seatVt = 0;
    int materials = 0;
    char material[32][24] = {};
    // the rock job
    int queued = 0;
    char note[200] = "";
};
SRWLOCK g_snapLock = SRWLOCK_INIT;
Snap g_snap;

void Note(const char* fmt, ...) {
    char t[200];
    va_list a; va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a);
    AcquireSRWLockExclusive(&g_snapLock); strcpy(g_snap.note, t); ReleaseSRWLockExclusive(&g_snapLock);
}

// ---- main thread
std::vector<game::Rock> g_queue;                           // rocks still to shoot (the nearest at the back)
int g_done = 0, g_gone = 0, g_failed = 0, g_logged = 0;   // this job: rocks shot, taken out whole, left as they were
std::size_t g_rocksBefore = 0;
float g_jobRadius = 0;
bool g_jobDestroy = false;
int g_tick = 0;

// where you are: the machine you drive, or your figure on foot, asked with this build's own position slot. The
// loader's PlayerPos asks vtable slot 22, which on 5c25db8fe242 is no longer the position (it moved to 23), so on
// that build it answers (0, 0, 0) wherever you stand. It is only the fallback here, and the origin is no answer.
bool PlayerAt(std::uintptr_t s, game::V3& p) {
    const std::uintptr_t m = ml->Controlled(s);
    if (m && game::MachinePos(m, p)) return true;
    double v[3];
    if (!ml->PlayerPos(s, v) || (v[0] == 0 && v[1] == 0 && v[2] == 0)) return false;
    p = { v[0], v[1], v[2] };
    return true;
}

// the bed the fill goes to: the machine you drive, else the nearest within 12 m that has one
bool Target(std::uintptr_t s, game::Bed& bed, std::uintptr_t& seat) {
    seat = ml->Controlled(s);
    bed = {};
    if (seat && game::BedOf(seat, bed)) return true;
    game::V3 me;
    if (!PlayerAt(s, me)) return false;
    double best = 12.0 * 12.0; bool found = false;
    for (std::size_t i = 0, n = game::MachineCount(s); i < n; ++i) {
        std::uintptr_t m = game::Machine(s, i);
        game::V3 p; game::Bed b{};
        if (!m || !game::BedOf(m, b) || !game::MachinePos(m, p)) continue;
        double d = game::Dist2(p, me);
        if (d < best) { best = d; bed = b; found = true; }
    }
    return found;
}

const char* KindOf(const game::Rock& r) { return r.moving ? "moving" : r.emerged ? "out" : "in ground"; }

void StartGravel(std::uintptr_t s, float radius, int maxRocks, bool bedded, bool destroy) {
    if (game::Guest(s)) { Note("In someone else's game the host decides: nothing was changed."); return; }
    // taking rocks out whole: only alone, and only on a build whose removal is known. Else they are broken as before
    destroy = destroy && game::CanRemoveRocks() && !game::Networked(s);
    game::V3 me;
    if (!PlayerAt(s, me)) { Note("Where you are is not known yet."); return; }
    std::vector<game::Rock> found(static_cast<std::size_t>(maxRocks));
    int total = 0; game::RockTally t;
    int got = game::RocksNear(s, me, radius, bedded, found.data(), maxRocks, &total, &t);
    found.resize(static_cast<std::size_t>(got));
    g_queue.assign(found.rbegin(), found.rend());
    g_done = g_gone = g_failed = g_logged = 0;
    g_jobRadius = radius;
    g_jobDestroy = destroy;
    g_rocksBefore = game::RockCount(s);
    ml->Log(MOD, "%s rocks:within %.0f m of (%.1f, %.1f, %.1f): %d moving, %d out of the ground, %d in it%s; "
            "%d taken; %zu rocks on the site", destroy ? "destroy" : "break", radius, me.x, me.y, me.z, t.moving, t.out,
            t.bedded, bedded ? " (in-ground ones included)" : "", got, g_rocksBefore);
    for (int i = 0; i < got && i < 5; ++i) {
        const game::Rock& r = found[static_cast<std::size_t>(i)];
        ml->Log(MOD, "  rock %u at (%.1f, %.1f, %.1f), %.2f m3, half %.2f %.2f %.2f, %s, %.1f m away", r.body, r.pos.x, r.pos.y,
                r.pos.z, r.volume, r.half[0], r.half[1], r.half[2], KindOf(r), std::sqrt(game::Dist2(r.pos, me)));
    }
    if (!got) Note("No rocks to %s within %.0f m.", destroy ? "destroy" : "break", radius);
    else Note("%s %d rock(s)...", destroy ? "Destroying" : "Breaking", got);
}

// a rock's list number shifts when the game takes one out: find each queued rock again by its body before its shot
void Requeue(std::uintptr_t s) {
    if (g_queue.empty()) return;
    game::V3 me;
    if (!PlayerAt(s, me)) return;
    std::vector<game::Rock> all(4096);
    int total = 0;
    int got = game::RocksNear(s, me, g_jobRadius + 30.0, true, all.data(), int(all.size()), &total, nullptr);
    std::vector<game::Rock> keep;
    for (auto& q : g_queue)
        for (int i = 0; i < got; ++i)
            if (all[std::size_t(i)].body == q.body) { keep.push_back(all[std::size_t(i)]); break; }
    g_queue.swap(keep);                                     // the missing ones went already (a neighbour's shot took them)
}

void StepGravel(std::uintptr_t s) {
    // a few shots a tick: each is a small blast, and many at once can stall a frame. Taking a rock out whole is
    // light work next to a shot, so more of those fit in a tick
    const char* const job = g_jobDestroy ? "destroy rocks" : "break rocks";
    for (int k = 0, shots = 0; k < 8 && shots < 2; ++k) {
        Requeue(s);
        if (g_queue.empty()) break;
        game::Rock r = g_queue.back(); g_queue.pop_back();
        char why[200];
        // with Destroy, a rock out of the ground goes whole; one still in the ground is only ever broken out of it
        const bool whole = g_jobDestroy && (r.moving || r.emerged);
        if (!whole) ++shots;
        if (whole ? game::RemoveRock(s, r, why, sizeof why) : game::RockToGravel(s, r, why, sizeof why)) {
            ++(whole ? g_gone : g_done);
            if (g_logged < 5) { ml->Log(MOD, "%s:%s", job, why); ++g_logged; }
        } else {
            ++g_failed;
            if (g_logged < 12) { ml->Log(MOD, "%s:not done: %s", job, why); ++g_logged; }
        }
    }
    if (g_queue.empty() && (g_done || g_gone || g_failed)) {
        std::size_t after = game::RockCount(s);
        ml->Log(MOD, "%s:%d shot, %d taken out whole, %d not; rocks on the site %zu -> %zu", job, g_done, g_gone, g_failed,
                g_rocksBefore, after);
        char t[160]; int at = 0;
        if (g_gone) at += snprintf(t + at, sizeof t - at, "%d rock(s) destroyed", g_gone);
        if (g_done || !g_gone) at += snprintf(t + at, sizeof t - at, "%s%d rock(s) broken", at ? ", " : "", g_done);
        if (g_failed) snprintf(t + at, sizeof t - at, ", %d left as they were (modloader.log says why)", g_failed);
        ml->Toast(t);
        Note("%s", t);
        g_done = g_gone = g_failed = 0;
    }
}

void DoFill(std::uintptr_t s, const char* material, float m3) {
    game::Bed bed; std::uintptr_t seat = 0;
    if (!Target(s, bed, seat)) { Note("No bed here: drive a hauler or a hook truck with a tipper box, or stand by one."); return; }
    int mi = game::MaterialIndex(s, material);
    if (mi < 0) { Note("This site has no material called %s.", material); return; }
    char name[48] = "?"; game::MachineName(bed.box ? bed.box : bed.machine, name, sizeof name);
    char why[200];
    double laid = game::FillBed(s, bed, mi, m3, why, sizeof why);
    ml->Log(MOD, "fill bed: %s %s, %.1f m3 of %s asked: %s", game::BedName(bed.kind), name, m3, material, why);
    if (laid < 0) { Note("Not filled: %s.", why); return; }
    char t[160];
    if (laid < 0.01) snprintf(t, sizeof t, "Nothing went into %s: it is full, or not yours", name);
    else snprintf(t, sizeof t, "%.1f m3 of %s in %s", laid, material, name);
    ml->Toast(t);
    Note("%s.", t);
}

void Refresh(std::uintptr_t s) {
    Snap n;
    AcquireSRWLockShared(&g_snapLock); strcpy(n.note, g_snap.note); ReleaseSRWLockShared(&g_snapLock);
    float radius;
    AcquireSRWLockShared(&g_askLock); radius = g_ask.radius; ReleaseSRWLockShared(&g_askLock);
    n.site = game::SiteOk(s);
    if (n.site) {
        n.guest = game::Guest(s);
        n.net = game::Networked(s);
        n.canDestroy = game::CanRemoveRocks();
        n.rocks = int(game::RockCount(s));
        game::V3 me;
        n.pos = PlayerAt(s, me);
        if (n.pos) { game::Rock tmp[1]; int total = 0; game::RocksNear(s, me, radius, false, tmp, 1, &total, &n.around); }
        game::Bed bed; std::uintptr_t seat = 0;
        if (Target(s, bed, seat)) {
            n.bed = true; n.fillable = bed.fillable;
            game::MachineName(bed.box ? bed.box : bed.machine, n.bedName, sizeof n.bedName);
            snprintf(n.bedKind, sizeof n.bedKind, "%s", game::BedName(bed.kind));
            n.aboard = game::Aboard(s, bed);
        }
        // a machine you sit in that has no bed this knows (on foot you "drive" your walker: that is no machine to name)
        if (seat && !n.bed && !game::IsWalker(seat)) { game::MachineName(seat, n.seatName, sizeof n.seatName); n.seatVt = game::VtableRva(seat); }
        n.materials = game::MaterialCount(s);
        if (n.materials > 32) n.materials = 32;
        for (int i = 0; i < n.materials; ++i) game::MaterialName(s, i, n.material[i], sizeof n.material[i]);
    }
    n.queued = int(g_queue.size());
    AcquireSRWLockExclusive(&g_snapLock); g_snap = n; ReleaseSRWLockExclusive(&g_snapLock);
}

void OnTick(uintptr_t site) {
    if (ml->KeyPressed(MOD, "menu")) g_open = !g_open;
    if (!g_ok || !site || !game::SiteOk(site)) { g_queue.clear(); return; }
    Ask ask;
    AcquireSRWLockShared(&g_askLock); ask = g_ask; ReleaseSRWLockShared(&g_askLock);
    if (ml->KeyPressed(MOD, "break rocks")) g_wantGravel = true;
    if (ml->KeyPressed(MOD, "fill bed")) g_wantFill = true;

    if (g_wantGravel.exchange(false) && g_queue.empty()) StartGravel(site, ask.radius, ask.maxRocks, ask.bedded, ask.destroy);
    if (!g_queue.empty()) StepGravel(site);
    if (g_wantFill.exchange(false)) DoFill(site, ask.material, ask.m3);

    // what the sheet shows: only while it is open (or a job runs), a few times a second
    if ((g_open && ++g_tick % 15 == 0) || !g_queue.empty()) Refresh(site);
}

// ---- the sheet (drawing thread)
bool g_mouse = false;

void Line(const char* label, const char* value, bool red = false) {
    const float k = paper::S();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos(); float full = ImGui::GetContentRegionAvail().x, h = std::floor(21 * k);
    float vw;
    { paper::Font f(paper::fMonoBold, paper::kMono * 0.95f); ImVec2 ts = ImGui::CalcTextSize(value); vw = ts.x;
      dl->AddText(ImVec2(p.x + full - ts.x, p.y + std::floor((h - ts.y) * 0.5f)), red ? paper::kRed : paper::kInk, value); }
    { paper::Font f(paper::fLabel, paper::kLabel * 0.95f); ImVec2 ts = ImGui::CalcTextSize(label);
      dl->AddText(ImVec2(p.x, p.y + std::floor((h - ts.y) * 0.5f)), paper::kInk, label);
      paper::Leader(dl, p.x + ts.x + 8 * k, p.x + full - vw - 8 * k, p.y + h * 0.66f, 0.4f); }
    ImGui::Dummy(ImVec2(full, h));
}

// small text wrapped at whole words (the game's ImGui breaks inside words at this size)
void Wrapped(const char* text, ImU32 col = paper::kMuted) {
    paper::Font f(paper::fLabel, paper::kSmall);
    const float full = ImGui::GetContentRegionAvail().x;
    ImGui::PushStyleColor(ImGuiCol_Text, col);
    const char* p = text;
    char line[256];
    while (*p) {
        size_t len = 0, fit = 0;
        const char* q = p;
        while (true) {
            const char* w = q; while (*w && *w != ' ') ++w;                 // the next word ends at w
            size_t cand = size_t(w - p);
            if (cand >= sizeof line) break;
            memcpy(line, p, cand); line[cand] = 0;
            if (fit && ImGui::CalcTextSize(line).x > full) break;
            fit = cand; len = cand;
            if (!*w) break;
            q = w + 1;
        }
        if (!fit) { len = strlen(p) < sizeof line - 1 ? strlen(p) : sizeof line - 1; }
        memcpy(line, p, len); line[len] = 0;
        ImGui::TextUnformatted(line);
        p += len;
        while (*p == ' ') ++p;
    }
    ImGui::PopStyleColor();
}

bool WideButton(const char* label, bool on, const char* offWhy, bool red = true) {
    ImGui::BeginDisabled(!on);
    bool hit = paper::Button(label, ImVec2(ImGui::GetContentRegionAvail().x, 0), false);
    ImGui::EndDisabled();
    if (!on && offWhy) Wrapped(offWhy, red ? paper::kRed : paper::kMuted);
    return hit && on;
}

void OnFrame(uintptr_t) {
    if (!g_open) { if (g_mouse) { ml->FreeMouse(MOD, 0); g_mouse = false; } return; }
    MLImGui g;
    if (!ml->ImGui(&g)) return;
    paper::Begin(g);
    if (!g_mouse) { ml->FreeMouse(MOD, 1); g_mouse = true; }

    Snap s;
    AcquireSRWLockShared(&g_snapLock); s = g_snap; ReleaseSRWLockShared(&g_snapLock);
    Ask ask;
    AcquireSRWLockShared(&g_askLock); ask = g_ask; ReleaseSRWLockShared(&g_askLock);
    Ask before = ask;

    const float k = paper::S();
    ImGui::SetNextWindowPos(ImVec2(60 * k, 140 * k), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(440 * k, 0), ImGuiCond_Always);
    const ImGuiWindowFlags fl = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##trainer_plus", nullptr, fl)) {
        paper::Sheet();
        char key[24] = ""; ml->KeyName(MOD, "menu", key, sizeof key);
        char tip[48]; snprintf(tip, sizeof tip, "Close (%s)", key[0] ? key : "no key");
        if (paper::Title("TRAINER PLUS", tip)) g_open = false;

        if (!g_ok) Wrapped(game::Status(), paper::kRed);
        else if (!s.site) Wrapped("Load into a site to use this.");
        else {
            if (s.guest) Wrapped("Someone else's game: the host decides, nothing here changes it.", paper::kRed);

            // ---- rocks
            paper::Sub("Break rocks");
            paper::Slider("##radius", "Radius", &ask.radius, 2, 60, "%.0f m");
            float mx = float(ask.maxRocks);
            if (paper::Slider("##max", "At most", &mx, 1, 200, "%.0f rocks")) ask.maxRocks = int(mx + 0.5f);
            char v[64];
            snprintf(v, sizeof v, "%d", s.around.out + s.around.moving); Line("Broken rocks (out of the ground)", v);
            snprintf(v, sizeof v, "%d", s.around.bedded); Line("Rocks still in the ground", v);
            static const char* const both[] = { "Broken ones only", "Also in the ground" };
            int pick = paper::ButtonRow(both, ask.bedded ? 1 : 0, 100);
            if (pick >= 0) ask.bedded = pick == 1;
            // break them smaller, or take the ones out of the ground off the site whole (alone, on a build that has it)
            static const char* const how[] = { "Break smaller", "Destroy" };
            pick = paper::ButtonRow(how, ask.destroy ? 1 : 0, 110);
            if (pick >= 0) ask.destroy = pick == 1;
            const bool destroy = ask.destroy && s.canDestroy && !s.net;
            const int targets = s.around.out + s.around.moving + (ask.bedded ? s.around.bedded : 0);
            const bool busy = s.queued > 0;
            char why[96] = "";
            if (s.guest) snprintf(why, sizeof why, "Only the host can do this.");
            else if (busy) snprintf(why, sizeof why, "Working: %d left...", s.queued);
            else if (!targets) snprintf(why, sizeof why, "No rocks of that kind within %.0f m.", ask.radius);
            // the reason a button is off: red only when it is about who may do it, else a plain hint
            if (WideButton(destroy ? "Destroy them" : "Break them", !s.guest && !busy && targets > 0, why, s.guest)) g_wantGravel = true;
            if (ask.destroy && !s.canDestroy)
                Wrapped("Destroy is not known for this game build: rocks are broken smaller instead.", paper::kRed);
            else if (ask.destroy && s.net)
                Wrapped("Destroy is off in a game with others (it may not reach their games): rocks are broken smaller instead.", paper::kRed);
            else if (destroy)
                Wrapped(ask.bedded ? "Every rock out of the ground is taken off the site whole, in one press: nothing is left of it. "
                                     "A rock still in the ground is broken out of it first; press again for its pieces."
                                   : "Every rock out of the ground is taken off the site whole, in one press: nothing is left of it, "
                                     "no gravel either.");
            else
                Wrapped("Each rock is hit by the crusher's own rock shot and breaks into 1 to 4 smaller pieces, as in the "
                        "crusher's jaw. Press again to break them smaller; the smallest go to nothing.");

            // ---- fill
            paper::Sub("Fill a bed");
            if (s.bed) {
                Line(s.bedKind, s.bedName);
                if (s.aboard >= 0) { snprintf(v, sizeof v, "%.1f m3", s.aboard); Line("Aboard now", v); }
            } else if (s.seatName[0]) {
                snprintf(v, sizeof v, "%s (+0x%X)", s.seatName, s.seatVt); Line("No known bed on", v, true);
            } else Line("Bed", "none near");

            // the materials, as buttons that wrap
            const float full = ImGui::GetContentRegionAvail().x, gap = 4 * k;
            float x = 0;
            for (int i = 0; i < s.materials; ++i) {
                if (!s.material[i][0]) continue;
                float w = paper::ButtonW(s.material[i], paper::kCaps * 0.8f);
                if (x > 0 && x + gap + w <= full) { ImGui::SameLine(0, gap); x += gap + w; } else x = w;
                ImGui::PushID(i);
                if (paper::Button(s.material[i], ImVec2(w, 0), !_stricmp(s.material[i], ask.material), paper::kCaps * 0.8f, std::floor(24 * k)))
                    snprintf(ask.material, sizeof ask.material, "%s", s.material[i]);
                ImGui::PopID();
            }
            paper::Slider("##m3", "Amount", &ask.m3, 0.5f, 40, "%.1f m3");
            char b[64]; snprintf(b, sizeof b, "Fill with %s", ask.material);
            why[0] = 0;
            if (s.net) snprintf(why, sizeof why, "Off in a game with others: the fill may not reach their games.");
            else if (!s.bed) snprintf(why, sizeof why, "Drive a hauler or a hook truck with a tipper box, or stand by one.");
            else if (!s.fillable) snprintf(why, sizeof why, "A %s cannot be filled yet.", s.bedKind);
            if (WideButton(b, !s.net && s.bed && s.fillable, why, s.net)) g_wantFill = true;
            Wrapped("The game's own fill: it stops when the bed is full, and only fills a machine of yours.");
        }
        if (s.note[0]) { paper::Rule(); Wrapped(s.note, paper::kInk); }
        paper::KeepOnScreen();
    }
    ImGui::End();

    // settings: written to the file once a slider is let go, and only what changed since the last write
    if (!Same(ask, before)) {
        AcquireSRWLockExclusive(&g_askLock); g_ask = ask; ReleaseSRWLockExclusive(&g_askLock);
    }
    static Ask saved = ask;
    if (!ImGui::IsMouseDown(0) && !Same(ask, saved)) {
        if (ask.radius != saved.radius) SaveF("radius", ask.radius, "%.0f");
        if (ask.maxRocks != saved.maxRocks) SaveF("max rocks", float(ask.maxRocks), "%.0f");
        if (ask.m3 != saved.m3) SaveF("fill m3", ask.m3, "%.1f");
        if (strcmp(ask.material, saved.material)) ml->SetSetting(MOD, "fill material", ask.material);
        if (ask.bedded != saved.bedded) ml->SetSetting(MOD, "include rocks in the ground", ask.bedded ? "true" : "false");
        if (ask.destroy != saved.destroy) ml->SetSetting(MOD, "destroy rocks", ask.destroy ? "true" : "false");
        saved = ask;
    }
}
}  // namespace

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    if (!(ml = MLBind())) return TRUE;                     // no Mod Loader 2.0: do nothing
    // the game's build: by the loader's own word when it has it (API 3), and by the routines' bytes always
    g_ok = game::Init(ml->game, ml->version >= 3 ? ml->game_id : nullptr);
    ml->Log(MOD, "%s", game::Status());
    // in a game with others, and who hosts: by the loader's own word when it has it (API 5, loader 2.3.1)
    if (ml->version >= 5 && ml->Session) game::UseSession(ml->Session);

    Ask a;
    a.radius = SettingF("radius", 15, 2, 60);
    a.maxRocks = int(SettingF("max rocks", 40, 1, 200));
    a.bedded = SettingB("include rocks in the ground", false);
    a.destroy = SettingB("destroy rocks", false);
    a.m3 = SettingF("fill m3", 6, 0.5f, 40);
    ml->Setting(MOD, "fill material", a.material, sizeof a.material);
    if (!a.material[0]) strcpy(a.material, "gravel");
    g_ask = a;

    int t = ml->Subscribe(MOD, ML_TICK, (void*)&OnTick);
    int f = ml->Subscribe(MOD, ML_FRAME, (void*)&OnFrame);
    char key[24] = ""; ml->KeyName(MOD, "menu", key, sizeof key);
    ml->Log(MOD, "tick %s, frame %s; %s opens the sheet", t ? "on" : "NOT available", f ? "on" : "NOT available",
            key[0] ? key : "(no key)");
    return TRUE;
}

// the loader's hot reload (2.4.0, modder mode) calls this before it frees this build: give the mouse back
extern "C" __declspec(dllexport) void MLUnload(void) {
    if (ml && g_mouse) ml->FreeMouse(MOD, 0);
    g_mouse = false;
}
