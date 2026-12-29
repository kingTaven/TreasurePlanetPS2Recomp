// Treasure Planet PS2 Recompiled: everything the start program does without a window. GPL-3.0-or-later, see LICENSE.
#pragma once
#include <filesystem>
#include <functional>
#include <string>

namespace tp {
namespace fs = std::filesystem;

// How far a long step is (0 to 1) and what it does, in words for the player. Returning false asks it to stop.
using Say = std::function<bool(float part, const std::string &text)>;

struct Places {
    fs::path install;  // the folder of this program
    fs::path engine;   // install/engine: ps2-native-recomp with our changes; the setup builds in there
    fs::path data;     // saves, settings, logs: --data, RECOMPLAUNCHER_DATA, or the folder "data" beside this program
};
Places find_places(const std::string &data_argument);
std::string version();  // of this release

struct Disc {
    bool good = false;
    bool packed = false;  // a .chd: it can only be checked once it is unpacked
    std::string reason;   // when it is not good: one or two sentences a player can act on
};
Disc check_disc(const fs::path &file);

struct Options {  // data/options.ini
    bool level_select = false, all_levels = false, skip_logos = false, fullscreen = false;
};
Options read_options(const Places &);
void write_options(const Places &, const Options &);
void write_first_keys(const Places &);  // data/keys.ini, if there is none yet, and the lines it must have
std::string read_key(const Places &, const std::string &name, const std::string &otherwise);  // one line of data/keys.ini
void write_key(const Places &, const std::string &name, const std::string &value);
fs::path remembered_disc(const Places &);
void remember_disc(const Places &, const fs::path &);

bool built(const Places &);  // the game of this very release is there
bool setup(const Places &, const fs::path &disc, const Say &, std::string &problem);
std::string save_icon(const std::string &model);  // the figure of the game's own save as an .ico, or nothing (save_icon.cpp)
int play(const Places &, fs::path disc, const Options &, std::string &problem);  // comes back when the game is closed

std::string text(const fs::path &);  // UTF-8
fs::path path(const std::string &);  // from UTF-8
std::string env(const char *name);
}  // namespace tp
