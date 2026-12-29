// Treasure Planet PS2 Recompiled: the start window, made with recomp-ui (MIT) and its PlayStation 2 look. GPL-3.0-or-later, see LICENSE.
// The first time it asks for the disc and builds the game; after that it shows the options and Play.
#include "core.hpp"
#include "recomp_launcher.h"
#include "launcher_profile.h"
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <thread>

namespace {
const tp::Places *g_places;
tp::Options *g_options;
std::string g_disc;

template <std::size_t N> void put(char (&to)[N], const std::string &s) { std::snprintf(to, N, "%s", s.c_str()); }

// The start window shows the game's icon too, once the setup has drawn it from the disc. This program's file keeps ours: the download
// holds nothing of the game.
void show_icon(const tp::fs::path &icon) {
    std::thread([icon] {
        for (int i = 0; i < 200; ++i, Sleep(50)) {
            HWND window = nullptr;
            EnumWindows([](HWND w, LPARAM found) -> BOOL {
                DWORD process = 0;
                wchar_t kind[16]{};
                GetWindowThreadProcessId(w, &process), GetClassNameW(w, kind, 16);
                if (process != GetCurrentProcessId() || std::wcscmp(kind, L"SDL_app") || !IsWindowVisible(w)) return TRUE;  // SDL has unseen ones as well
                *reinterpret_cast<HWND *>(found) = w;
                return FALSE;
            }, LPARAM(&window));
            if (!window) continue;
            for (const auto &[kind, size] : {std::pair<WPARAM, int>{ICON_BIG, 256}, {ICON_SMALL, 32}})
                if (HANDLE picture = LoadImageW(nullptr, icon.c_str(), IMAGE_ICON, size, size, LR_LOADFROMFILE)) SendMessageW(window, WM_SETICON, kind, LPARAM(picture));
            return;
        }
    }).detach();
}

int prepare(const char *source, char *out, size_t cap, char *error, size_t error_cap, RecompLauncherCPrepareProgressFn report, void *ctx) {
    std::string problem;
    const bool fine = tp::setup(*g_places, tp::path(source ? source : ""), [&](float part, const std::string &words) {
        if (report) report(ctx, part, words.c_str());
        return true;
    }, problem);
    std::snprintf(out, cap, "%s", source ? source : "");
    if (fine) show_icon(g_places->engine / "build" / "icon.ico");
    std::snprintf(error, error_cap, "%s", problem.c_str());
    return fine;
}

int look_at_disc(const char *file, RecompLauncherCDiscVerify *out) {
    std::memset(out, 0, sizeof *out);
    const tp::Disc d = tp::check_disc(tp::path(file ? file : ""));
    out->iso_ok = d.good, out->verdict = d.good ? 1 : 3;
    out->serial_status = d.good ? RECOMP_SERIAL_LISTED : RECOMP_SERIAL_NOT_LISTED;
    if (d.good) put(out->serial, "SCUS-97146"), put(out->region, "NTSC-U");
    put(out->expected_serials, "SCUS-97146");
    return 1;
}

int keep_disc(void *, const char *file, const char *) {
    g_disc = file ? file : "";
    return 0;
}

// ---- the options as entries of the window's Mods page -------------------------------------------------------------------------
struct Entry {
    const char *id, *name, *group, *words;
    bool tp::Options::*on;
};
constexpr Entry kEntries[] = {
    {"skip_logos", "Skip the logos", "Start", "Straight to the title screen, without the logos and the opening film.", &tp::Options::skip_logos},
    {"all_levels", "Every level open", "Extras", "Every level can be picked on the map from the start.", &tp::Options::all_levels},
    {"level_select", "Level Select", "Extras", "The developers' own menu instead of the title screen: every level, boss and test place.", &tp::Options::level_select},
};
const Entry *entry(const char *id) {
    for (const Entry &e : kEntries)
        if (id && !std::strcmp(e.id, id)) return &e;
    return nullptr;
}
int feature(void *, int i, RecompLauncherCModFeature *out) {
    if (i < 0 || i >= int(std::size(kEntries))) return 0;
    const Entry &e = kEntries[i];
    std::memset(out, 0, sizeof *out);
    put(out->id, e.id), put(out->package_id, "treasure-planet"), put(out->package_name, "Treasure Planet"), put(out->name, e.name);
    put(out->package_version, tp::version()), put(out->group, e.group), put(out->description, e.words);
    out->enabled = g_options->*e.on, out->quick = 1;
    return 1;
}
int switch_feature(void *, const char *, const char *id, int on) {
    const Entry *e = entry(id);
    if (e) g_options->*e->on = on;
    return e != nullptr;
}
int package(void *, int i, RecompLauncherCModPackage *out) {
    if (i) return 0;
    std::memset(out, 0, sizeof *out);
    put(out->id, "treasure-planet"), put(out->name, "Treasure Planet"), put(out->version, tp::version()), out->enabled = 1;
    return 1;
}
constexpr const char *kSizes[] = {"1x (as on the console)", "2x", "3x", "4x", "5x", "6x", "7x", "8x"};
constexpr int kSizeValues[] = {1, 2, 3, 4, 5, 6, 7, 8};
constexpr const char *kDiscs[] = {"*.iso", "*.chd"};
constexpr char kCredits[] =
    "Treasure Planet PS2 Recompiled\n\n"
    "ps2-native-recomp by exoteric33 and contributors turns the game's code into a PC program.\n"
    "It began as ps2-web-recomp by Samir Nuri.\n"
    "The PCSX2 team wrote the graphics code that draws the picture.\n"
    "recomp-ui by Matthew Stanley is this window.\n\n"
    "Made with the help of AI (Claude).\n\n"
    "Treasure Planet belongs to Disney, the PlayStation 2 to Sony. Neither has anything to do with this project.";
}  // namespace

int launcher(const tp::Places &places, tp::Options &options, std::string disc) {
    g_places = &places, g_options = &options;
    g_disc = disc.empty() ? tp::text(tp::remembered_disc(places)) : disc;
    tp::write_first_keys(places);

    RecompLauncherCModProvider mods{};
    mods.package_count = [](void *) { return 1; };
    mods.package_get = package;
    mods.feature_count = [](void *) { return int(std::size(kEntries)); };
    mods.feature_get = feature;
    mods.feature_enable = switch_feature;
    mods.commit = [](void *, const char *) { return 1; };
    mods.last_error = [](void *) { return ""; };

    RecompLauncherCGameInfo game{};
    launcher_profile_apply("ps2", &game);
    game.name = "Treasure Planet";
    game.region = "NTSC-U";
    game.num_players = 1;
    game.hide_rebind = 1;  // F1 in the game changes every key and button
    game.widescreen_supported = 1;
    game.has_supersampling = 1;
    game.internal_resolution_labels = kSizes, game.internal_resolution_values = kSizeValues, game.num_internal_resolutions = int(std::size(kSizes));
    game.disc_verify = look_at_disc;
    game.rom_patterns = kDiscs, game.num_rom_patterns = 2, game.rom_filter_desc = "PlayStation 2 disc image (.iso, .chd)";
    game.rom_help = "Treasure Planet for the PlayStation 2, USA release (SCUS-97146), made from your own disc.";
    game.credits_text = kCredits;
    game.mods = &mods;
    game.dashboard_quick_controls = 1;
    game.setup_wizard_supported = 1;
    game.needs_setup = !tp::built(places);
    game.prepare_required_before_continue = game.needs_setup;
    game.prepare_use_selected_rom = 1;
    game.prepare_with_progress = prepare;
    game.prepare_section_title = "Build the game from your disc";
    game.prepare_disc_label = "Build the game";
    game.prepare_disc_note = "The first time this downloads the build tools and libraries from their makers' pages (360 MB) and takes a few minutes.";
    game.prepare_busy_status = "Building the game";
    game.prepare_success_status = "Ready to play";
    game.persist_setup = keep_disc;
    game.host_persists_paths = 1;

    RecompLauncherCSettings s{};
    s.enable_audio = 1;
    s.fullscreen = options.fullscreen;
    s.internal_resolution = std::atoi(tp::read_key(places, "scale", "2").c_str());
    s.widescreen = tp::read_key(places, "widescreen", "off") == "on";
    s.volume = std::atoi(tp::read_key(places, "volume", "100").c_str());
    s.player_src[0] = 1;
    const RecompLauncherCSettings before = s;

    recomp_launcher_set_game_version(tp::version().c_str());
    char chosen[4096] = "";
    const std::string home = tp::text(places.install);
    if (!game.needs_setup) show_icon(places.engine / "build" / "icon.ico");
    const int answer = recomp_launcher_run_window("Treasure Planet PS2 Recompiled", &s, &game, home.c_str(), g_disc.c_str(), chosen, sizeof chosen);
    if (answer == 2) {
        MessageBoxW(nullptr, L"The start window could not open. Update your graphics driver, or start the game from RecompLauncher.", L"Treasure Planet PS2 Recompiled", MB_ICONWARNING);
        return 1;
    }
    options.fullscreen = s.fullscreen;
    tp::write_options(places, options);
    if (s.internal_resolution != before.internal_resolution) tp::write_key(places, "scale", std::to_string(s.internal_resolution));
    if (s.widescreen != before.widescreen) tp::write_key(places, "widescreen", s.widescreen ? "on" : "off");
    if (s.volume != before.volume) tp::write_key(places, "volume", std::to_string(s.volume));
    if (answer != 0) return 0;
    if (*chosen) g_disc = chosen;
    std::string problem;
    const int code = tp::play(places, tp::path(g_disc), options, problem);
    if (!problem.empty()) MessageBoxW(nullptr, tp::path(problem).c_str(), L"Treasure Planet PS2 Recompiled", MB_ICONWARNING);
    return code;
}
