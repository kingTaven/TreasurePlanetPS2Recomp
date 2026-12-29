// Treasure Planet PS2 Recompiled: the program a player starts. GPL-3.0-or-later, see LICENSE.
//
//   TreasurePlanetPS2.exe                                   the start window (or the setup, the first time)
//   TreasurePlanetPS2.exe --no-launcher [--disc FILE]       straight into the game
//   TreasurePlanetPS2.exe --prepare --disc FILE             the setup without a window: prints "progress 0.4 words"
//   TreasurePlanetPS2.exe --check-disc FILE                 says whether a disc image is the right one
//   --data FOLDER   where saves, settings and logs go       --fullscreen, --level-select, --all-levels, --skip-logos: for this start
#include "core.hpp"
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <vector>

int launcher(const tp::Places &, tp::Options &, std::string disc);  // launcher.cpp

namespace {
void print(const std::string &s) {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!out || out == INVALID_HANDLE_VALUE) {  // a program with windows has no console of its own: use the one it was typed in
        if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
        out = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        SetStdHandle(STD_OUTPUT_HANDLE, out);
    }
    DWORD n = 0;
    WriteFile(out, (s + "\n").c_str(), DWORD(s.size() + 1), &n, nullptr);
}
}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int n = 0;
    wchar_t **raw = CommandLineToArgvW(GetCommandLineW(), &n);
    std::vector<std::string> a;
    for (int i = 1; i < n; ++i) a.push_back(tp::text(raw[i]));
    std::string disc, data, check;
    bool prepare = false, direct = false, window = false;
    std::vector<std::string> on;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const auto value = [&](std::string &to) {  // --disc FILE and --disc=FILE
            const std::size_t is = a[i].find('=');
            if (is != std::string::npos) to = a[i].substr(is + 1);
            else if (i + 1 < a.size()) to = a[++i];
        };
        const std::string name = a[i].substr(0, a[i].find('='));
        if (name == "--disc" || name == "--game") value(disc);
        else if (name == "--data") value(data);
        else if (name == "--check-disc") value(check);
        else if (name == "--prepare") prepare = true;
        else if (name == "--no-launcher") direct = true;
        else if (name == "--launcher") window = true;
        else if (name == "--version") return print(tp::version()), 0;
        else if (name == "--fullscreen" || name == "--level-select" || name == "--all-levels" || name == "--skip-logos") on.push_back(name);
        else return print("This program doesn't know " + a[i] + "."), 2;
    }
    if (!check.empty()) {
        const tp::Disc d = tp::check_disc(tp::path(check));
        print(d.good ? d.packed ? "A .chd file. The setup unpacks it, then it can be checked." : "This is the right disc." : d.reason);
        return d.good ? 0 : 1;
    }
    const tp::Places places = tp::find_places(data);
    std::string problem;
    if (prepare) {
        std::string before;
        const bool fine = tp::setup(places, tp::path(disc), [&](float part, const std::string &words) {
            char line[400];
            std::snprintf(line, sizeof line, "progress %.3f %s", part, words.c_str());
            if (line != before) print(before = line);
            return true;
        }, problem);
        if (fine) return 0;
        if (const tp::Disc d = tp::check_disc(tp::path(disc)); !d.good) print("wrong-input game " + problem);
        print(problem);
        return 1;
    }
    tp::Options options = tp::read_options(places);
    tp::write_options(places, options);  // the file is there with every line explained from the first start on
    if (window || (!direct && tp::env("RECOMPLAUNCHER").empty()) || !tp::built(places)) return launcher(places, options, disc);
    for (const auto &o : on) {
        if (o == "--fullscreen") options.fullscreen = true;
        if (o == "--level-select") options.level_select = true;
        if (o == "--all-levels") options.all_levels = true;
        if (o == "--skip-logos") options.skip_logos = true;
    }
    if (tp::env("RECOMPLAUNCHER_MODE") == "bigpicture") options.fullscreen = true;
    const int code = tp::play(places, tp::path(disc), options, problem);
    if (!problem.empty()) print(problem);  // for whoever reads the output, like a launcher
    if (!problem.empty()) MessageBoxW(nullptr, tp::path(problem).c_str(), L"Treasure Planet PS2 Recompiled", MB_ICONWARNING);
    return code;
}
