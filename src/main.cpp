// Trainer Plus: a code mod for the Dirt Town Mod Loader 2.0, next to the Dirt Town Trainer.
//
//   Rocks to gravel   every loose rock within a radius of you is broken by the game's own rock shot (the one the
//                     crusher's jaw fires) with the blast's gravel share at 1, so it comes apart as gravel
//   Fill a bed        the bed you drive (or the nearest one) gets a load of any material, laid by the game's own fill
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
void SaveF(const char* name, float v, const char* fmt) {
    char t[32]; snprintf(t, sizeof t, fmt, v);
    ml->SetSetting(MOD, name, t);
}

// ---- what the sheet asks for (written on the drawing thread, taken on the main thread)
struct Ask { float radius = 15; int maxRocks = 40; char material[40] = "gravel"; float m3 = 6; };
SRWLOCK g_askLock = SRWLOCK_INIT;
Ask g_ask;
std::atomic<bool> g_wantGravel{ false }, g_wantFill{ false }, g_open{ false };

// ---- what the sheet shows (written on the main thread)
struct Snap {
    bool site = false, guest = false, pos = false;
    int looseNear = 0, rocks = 0;
    float radius = 0;
    // the bed the fill would go to
    bool bed = false, fillable = false;
    char bedName[48] = "", bedKind[24] = "";
    double aboard = -1;
    char nearName[48] = "";                                // the machine you sit in when it has no bed this knows
    unsigned nearVt = 0;
    int materials = 0;
    char material[32][24] = {};
    // the rock job
    int queued = 0, done = 0, failed = 0;
    char note[160] = "";
};
SRWLOCK g_snapLock = SRWLOCK_INIT;
Snap g_snap;

void Note(const char* fmt, ...) {
    char t[160];
    va_list a; va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a);
    AcquireSRWLockExclusive(&g_snapLock); strcpy(g_snap.note, t); ReleaseSRWLockExclusive(&g_snapLock);
}

// ---- main thread
std::vector<game::Rock> g_queue;                           // rocks still to shoot
int g_done = 0, g_failed = 0, g_logged = 0;
std::size_t g_rocksBefore = 0;
int g_tick = 0;

bool PlayerAt(std::uintptr_t s, game::V3& p) {
    double v[3];
    if (!ml->PlayerPos(s, v)) return false;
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

void StartGravel(std::uintptr_t s, float radius, int maxRocks) {
    if (game::Guest(s)) { Note("In someone else's game the host decides: nothing was changed."); return; }
    game::V3 me;
    if (!PlayerAt(s, me)) { Note("Where you are is not known yet."); return; }
    std::vector<game::Rock> found(static_cast<std::size_t>(maxRocks));
    int total = 0;
    int got = game::LooseRocksNear(s, me, radius, found.data(), maxRocks, &total);
    found.resize(std::size_t(got));
    g_queue.assign(found.rbegin(), found.rend());           // the nearest is taken first (from the back)
    g_done = g_failed = g_logged = 0;
    g_rocksBefore = game::RockCount(s);
    ml->Log(MOD, "rocks to gravel: %d loose rock(s) within %.0f m of (%.1f, %.1f, %.1f), %d taken; %zu rocks on the site",
            total, radius, me.x, me.y, me.z, got, g_rocksBefore);
    if (!got) Note("No loose rocks within %.0f m.", radius);
    else Note("Turning %d loose rock(s) into gravel...", got);
}

void Requeue(std::uintptr_t s);

void StepGravel(std::uintptr_t s) {
    // a few shots a tick: each is a small blast, and many at once can stall a frame
    for (int k = 0; k < 2; ++k) {
        Requeue(s);                                         // the list moves when a rock goes: find each again first
        if (g_queue.empty()) break;
        game::Rock r = g_queue.back(); g_queue.pop_back();
        char why[160];
        if (game::RockToGravel(s, r, why, sizeof why)) {
            ++g_done;
            if (g_logged < 5) { ml->Log(MOD, "rocks to gravel: %s", why); ++g_logged; }
        } else {
            ++g_failed;
            if (g_logged < 12) { ml->Log(MOD, "rocks to gravel: not done: %s", why); ++g_logged; }
        }
    }
    if (g_queue.empty() && (g_done || g_failed)) {
        std::size_t after = game::RockCount(s);
        ml->Log(MOD, "rocks to gravel: %d shot, %d not; rocks on the site %zu -> %zu", g_done, g_failed, g_rocksBefore, after);
        char t[128];
        if (g_failed) snprintf(t, sizeof t, "%d rock(s) to gravel, %d left (modloader.log says why)", g_done, g_failed);
        else snprintf(t, sizeof t, "%d rock(s) turned to gravel", g_done);
        ml->Toast(t);
        Note("%s", t);
        g_done = g_failed = 0;
    }
}

// a rock's list number shifts when the game takes one out: find each queued rock again by its body before its shot
void Requeue(std::uintptr_t s) {
    if (g_queue.empty()) return;
    std::size_t n = game::RockCount(s);
    std::vector<game::Rock> all(std::size_t(n < 4096 ? n : 4096) + 1);
    // everything queued was within the job's radius of the player: look a little wider in case they walked
    game::V3 me;
    if (!PlayerAt(s, me)) return;
    float radius;
    AcquireSRWLockShared(&g_askLock); radius = g_ask.radius; ReleaseSRWLockShared(&g_askLock);
    int total = 0;
    int got = game::LooseRocksNear(s, me, radius + 30.0, all.data(), int(all.size()), &total);
    for (auto& q : g_queue) {
        bool seen = false;
        for (int i = 0; i < got; ++i)
            if (all[std::size_t(i)].body == q.body) { q = all[std::size_t(i)]; seen = true; break; }
        if (!seen) q.body = 0xFFFFFFFFu;                     // gone already (broken by a neighbour's shot)
    }
    std::vector<game::Rock> keep;
    for (auto& q : g_queue) if (q.body != 0xFFFFFFFFu) keep.push_back(q);
    g_queue.swap(keep);
}

void DoFill(std::uintptr_t s, const char* material, float m3) {
    game::Bed bed; std::uintptr_t seat = 0;
    if (!Target(s, bed, seat)) { Note("No bed here: sit in a hook truck with a tipper box, or stand by one."); return; }
    int mi = game::MaterialIndex(s, material);
    if (mi < 0) { Note("This site has no material called %s.", material); return; }
    char name[48] = "?"; game::MachineName(bed.box ? bed.box : bed.machine, name, sizeof name);
    char why[160];
    double before = game::Aboard(s, bed);
    double laid = game::FillBed(s, bed, mi, m3, why, sizeof why);
    double after = game::Aboard(s, bed);
    ml->Log(MOD, "fill bed: %s %s, %.1f m3 of %s asked: %s; aboard %.2f -> %.2f m3", bed.kind, name, m3, material, why, before, after);
    if (laid < 0) { Note("Not filled: %s.", why); return; }
    char t[128];
    if (laid < 0.01) snprintf(t, sizeof t, "%s is full", name);
    else snprintf(t, sizeof t, "%.1f m3 of %s in %s", laid, material, name);
    ml->Toast(t);
    Note("%s (%.1f m3 aboard now).", t, after);
}

void Refresh(std::uintptr_t s) {
    Snap n;
    AcquireSRWLockShared(&g_snapLock); strcpy(n.note, g_snap.note); ReleaseSRWLockShared(&g_snapLock);
    float radius;
    AcquireSRWLockShared(&g_askLock); radius = g_ask.radius; ReleaseSRWLockShared(&g_askLock);
    n.site = game::SiteOk(s);
    if (n.site) {
        n.guest = game::Guest(s);
        n.rocks = int(game::RockCount(s));
        n.radius = radius;
        game::V3 me;
        n.pos = PlayerAt(s, me);
        if (n.pos) { game::Rock tmp[1]; game::LooseRocksNear(s, me, radius, tmp, 1, &n.looseNear); }
        game::Bed bed; std::uintptr_t seat = 0;
        if (Target(s, bed, seat)) {
            n.bed = true; n.fillable = bed.fillable;
            game::MachineName(bed.box ? bed.box : bed.machine, n.bedName, sizeof n.bedName);
            snprintf(n.bedKind, sizeof n.bedKind, "%s", bed.kind);
            n.aboard = game::Aboard(s, bed);
        }
        if (seat && !n.bed) { game::MachineName(seat, n.nearName, sizeof n.nearName); n.nearVt = game::VtableRva(seat); }
        n.materials = game::MaterialCount(s);
        if (n.materials > 32) n.materials = 32;
        for (int i = 0; i < n.materials; ++i) game::MaterialName(s, i, n.material[i], sizeof n.material[i]);
    }
    n.queued = int(g_queue.size()); n.done = g_done; n.failed = g_failed;
    AcquireSRWLockExclusive(&g_snapLock); g_snap = n; ReleaseSRWLockExclusive(&g_snapLock);
}

void OnTick(uintptr_t site) {
    if (ml->KeyPressed(MOD, "menu")) g_open = !g_open;
    if (!g_ok || !site || !game::SiteOk(site)) { g_queue.clear(); return; }
    Ask ask;
    AcquireSRWLockShared(&g_askLock); ask = g_ask; ReleaseSRWLockShared(&g_askLock);
    if (ml->KeyPressed(MOD, "rocks to gravel")) g_wantGravel = true;
    if (ml->KeyPressed(MOD, "fill bed")) g_wantFill = true;

    if (g_wantGravel.exchange(false) && g_queue.empty()) StartGravel(site, ask.radius, ask.maxRocks);
    if (!g_queue.empty()) StepGravel(site);
    if (g_wantFill.exchange(false)) DoFill(site, ask.material, ask.m3);

    if (++g_tick % 15 == 0 || !g_queue.empty()) Refresh(site);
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
    ImGui::SetNextWindowSize(ImVec2(420 * k, 0), ImGuiCond_Always);
    const ImGuiWindowFlags fl = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##trainer_plus", nullptr, fl)) {
        paper::Sheet();
        char key[24] = ""; ml->KeyName(MOD, "menu", key, sizeof key);
        char tip[48]; snprintf(tip, sizeof tip, "Close (%s)", key[0] ? key : "no key");
        if (paper::Title("TRAINER PLUS", tip)) g_open = false;

        if (!g_ok) { paper::Note(game::Status()); }
        else if (!s.site) { paper::Note("Load into a site to use this."); }
        else {
            if (s.guest) paper::Dim("Someone else's game: the host decides, nothing here changes it.", paper::kRed);

            // ---- rocks
            paper::Sub("Rocks to gravel");
            paper::Slider("##radius", "Radius", &ask.radius, 2, 60, "%.0f m");
            float mx = float(ask.maxRocks);
            if (paper::Slider("##max", "At most", &mx, 1, 200, "%.0f rocks")) ask.maxRocks = int(mx + 0.5f);
            char v[48];
            snprintf(v, sizeof v, "%d", s.looseNear); Line("Loose rocks within reach", v);
            const bool busy = s.queued > 0;
            ImGui::BeginDisabled(s.guest || busy || s.looseNear == 0);
            if (paper::Button(busy ? "Working..." : "Turn them to gravel", ImVec2(ImGui::GetContentRegionAvail().x, 0), false))
                g_wantGravel = true;
            ImGui::EndDisabled();
            paper::Note("Loose rocks are the ones blasted, broken or dug out. Each is broken by the crusher's own "
                        "rock shot with the blast's gravel share at 100 %, so it comes apart as gravel.");

            // ---- fill
            paper::Sub("Fill a bed");
            if (s.bed) {
                snprintf(v, sizeof v, "%s", s.bedName); Line(s.bedKind[0] ? s.bedKind : "bed", v);
                if (s.aboard >= 0) { snprintf(v, sizeof v, "%.1f m3", s.aboard); Line("Aboard now", v); }
            } else if (s.nearName[0]) {
                snprintf(v, sizeof v, "%s (+0x%X)", s.nearName, s.nearVt); Line("No known bed on", v, true);
            } else Line("Bed", "none near", true);

            // the materials, as buttons that wrap
            const float full = ImGui::GetContentRegionAvail().x, gap = 4 * k;
            float x = 0;
            for (int i = 0; i < s.materials; ++i) {
                if (!s.material[i][0]) continue;
                float w = paper::ButtonW(s.material[i], paper::kCaps * 0.8f);
                if (x > 0 && x + gap + w <= full) ImGui::SameLine(0, gap); else x = 0;
                ImGui::PushID(i);
                if (paper::Button(s.material[i], ImVec2(w, 0), !_stricmp(s.material[i], ask.material), paper::kCaps * 0.8f, std::floor(24 * k)))
                    snprintf(ask.material, sizeof ask.material, "%s", s.material[i]);
                ImGui::PopID();
                x += (x > 0 ? gap : 0) + w;
            }
            paper::Slider("##m3", "Amount", &ask.m3, 0.5f, 40, "%.1f m3");
            ImGui::BeginDisabled(s.guest || !s.bed || !s.fillable);
            char b[64]; snprintf(b, sizeof b, "Fill with %s", ask.material);
            if (paper::Button(b, ImVec2(ImGui::GetContentRegionAvail().x, 0), false)) g_wantFill = true;
            ImGui::EndDisabled();
            if (s.bed && !s.fillable) paper::Note("This kind of bed cannot be filled yet (only a hook truck's tipper box).");
            else paper::Note("Sit in a hook truck carrying a tipper box, or stand next to one. The game stops at a full bed.");
        }
        if (s.note[0]) { paper::Rule(); paper::Note(s.note); }
        paper::KeepOnScreen();
    }
    ImGui::End();

    // settings: kept when a slider is let go or a choice changes
    if (memcmp(&ask, &before, sizeof ask)) {
        AcquireSRWLockExclusive(&g_askLock); g_ask = ask; ReleaseSRWLockExclusive(&g_askLock);
        if (!ImGui::IsMouseDown(0)) {
            SaveF("radius", ask.radius, "%.0f"); SaveF("max rocks", float(ask.maxRocks), "%.0f");
            SaveF("fill m3", ask.m3, "%.1f"); ml->SetSetting(MOD, "fill material", ask.material);
        }
    } else if (ImGui::IsMouseReleased(0)) {
        SaveF("radius", ask.radius, "%.0f"); SaveF("max rocks", float(ask.maxRocks), "%.0f"); SaveF("fill m3", ask.m3, "%.1f");
    }
}
}  // namespace

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    if (!(ml = MLBind())) return TRUE;                     // no Mod Loader 2.0: do nothing
    // the game's build: by the loader's own word when it has it (API 3), and by the routines' bytes always
    if (ml->version >= 3 && ml->game_id && ml->game_id[0] && strcmp(ml->game_id, game::kBuild))
        ml->Log(MOD, "this is game build %s, not %s: everything stays off", ml->game_id, game::kBuild);
    else g_ok = game::Init(ml->game);
    ml->Log(MOD, "%s", game::Status());

    Ask a;
    a.radius = SettingF("radius", 15, 2, 60);
    a.maxRocks = int(SettingF("max rocks", 40, 1, 200));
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
