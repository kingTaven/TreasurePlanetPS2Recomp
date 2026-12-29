// Treasure Planet PS2 Recompiled: the disc check, the setup and the start of the game. GPL-3.0-or-later, see LICENSE.
#include "core.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>
#include <vector>

namespace tp {
namespace {
constexpr char kProgram[] = "SCUS_971.46";
constexpr char kProgramSha[] = "195248556c951767246d922022cf9a02a883e7d90d81b03a56c49f68b9a8780d";
constexpr char kGame[] = "tplanet";  // the engine's name for the game: engine/games/tplanet, engine/build/native-tplanet
// Words in free room of the game's program that our options look at (game/toggles.txt, game/options.pnach).
constexpr char kSelect[] = "002C4164", kLevels[] = "002C4168", kLogos[] = "002C416C";

std::wstring wide(const std::string &s) {
    std::wstring w(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size()));
    return w;
}
std::string narrow(const std::wstring &w) {
    std::string s(WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr);
    return s;
}
std::string read_file(const fs::path &p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
bool write_file(const fs::path &p, const std::string &s) {
    std::error_code e;
    fs::create_directories(p.parent_path(), e);
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << s;
    return bool(out.flush());
}
std::string trim(std::string s) {
    const auto junk = " \t\r\n";
    s.erase(0, std::min(s.find_first_not_of(junk), s.size()));
    s.erase(s.find_last_not_of(junk) + 1);
    return s;
}

// ---- SHA-256 (FIPS 180-4) ---------------------------------------------------------------------------------------------------
std::string sha256(const std::string &data) {
    static const std::array<std::uint32_t, 64> k = [] {  // the first 32 bits of the cube roots of the first 64 primes
        std::array<std::uint32_t, 64> t{};
        int n = 0;
        for (unsigned p = 2; n < 64; ++p) {
            bool prime = true;
            for (unsigned d = 2; d * d <= p; ++d) prime = prime && p % d;
            if (!prime) continue;
            unsigned __int128 lo = 0, hi = (unsigned __int128)8 << 32;  // floor(cbrt(p) * 2^32) by halving
            while (hi - lo > 1) {
                const unsigned __int128 m = (lo + hi) / 2;
                (m * m * m <= ((unsigned __int128)p << 96) ? lo : hi) = m;
            }
            t[n++] = std::uint32_t(lo);
        }
        return t;
    }();
    std::uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::string m = data + '\x80';
    m.resize((m.size() + 8 + 63) / 64 * 64);
    for (int i = 0; i < 8; ++i) m[m.size() - 1 - i] = char(std::uint64_t(data.size()) * 8 >> (8 * i));
    const auto rot = [](std::uint32_t x, int n) { return x >> n | x << (32 - n); };
    for (std::size_t at = 0; at < m.size(); at += 64) {
        std::uint32_t w[64], v[8];
        for (int i = 0; i < 16; ++i)
            w[i] = std::uint32_t(std::uint8_t(m[at + 4 * i])) << 24 | std::uint32_t(std::uint8_t(m[at + 4 * i + 1])) << 16 |
                   std::uint32_t(std::uint8_t(m[at + 4 * i + 2])) << 8 | std::uint8_t(m[at + 4 * i + 3]);
        for (int i = 16; i < 64; ++i)
            w[i] = w[i - 16] + (rot(w[i - 15], 7) ^ rot(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (rot(w[i - 2], 17) ^ rot(w[i - 2], 19) ^ w[i - 2] >> 10);
        std::copy(h, h + 8, v);
        for (int i = 0; i < 64; ++i) {
            const std::uint32_t a = v[7] + (rot(v[4], 6) ^ rot(v[4], 11) ^ rot(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + k[i] + w[i];
            const std::uint32_t b = (rot(v[0], 2) ^ rot(v[0], 13) ^ rot(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            for (int j = 7; j > 0; --j) v[j] = v[j - 1];
            v[4] += a;
            v[0] = a + b;
        }
        for (int i = 0; i < 8; ++i) h[i] += v[i];
    }
    char out[65];
    for (int i = 0; i < 8; ++i) std::snprintf(out + 8 * i, 9, "%08x", h[i]);
    return out;
}

// ---- the disc image ---------------------------------------------------------------------------------------------------------
struct Image {
    std::ifstream in;
    std::uint32_t root = 0, root_size = 0;
    std::uint64_t whole = 0;
    static std::uint32_t le(const char *p) { return std::uint8_t(p[0]) | std::uint8_t(p[1]) << 8 | std::uint8_t(p[2]) << 16 | std::uint32_t(std::uint8_t(p[3])) << 24; }
    std::string read(std::uint64_t at, std::size_t n) {
        std::string s(n, '\0');
        in.clear();
        in.seekg(std::streamoff(at));
        in.read(s.data(), std::streamsize(n));
        s.resize(std::size_t(in.gcount()));
        return s;
    }
    bool open(const fs::path &p) {
        in.open(p, std::ios::binary);
        const std::string v = in ? read(16 * 2048, 2048) : "";
        if (v.size() < 2048 || v.compare(1, 5, "CD001") != 0) return false;
        whole = std::uint64_t(le(&v[80])) * 2048;
        root = le(&v[156 + 2]), root_size = le(&v[156 + 10]);
        return true;
    }
    std::optional<std::string> file(const std::string &name) {  // "SYSTEM.CNF" in the top folder, "DISK0/NAME" in the folder DISK0
        std::uint32_t at = root, size = root_size;
        for (std::size_t from = 0;;) {
            const std::size_t to = std::min(name.find('/', from), name.size());
            const std::string dir = read(std::uint64_t(at) * 2048, std::min<std::uint32_t>(size, 1 << 20)), part = name.substr(from, to - from);
            bool found = false;
            for (std::size_t i = 0; i + 33 < dir.size() && !found;) {
                const std::size_t length = std::uint8_t(dir[i]);
                if (!length) { i = (i / 2048 + 1) * 2048; continue; }
                const std::string entry = dir.substr(i + 33, std::uint8_t(dir[i + 32]));
                if (entry.substr(0, entry.find(';')) == part) at = le(&dir[i + 2]), size = le(&dir[i + 10]), found = true;
                i += length;
            }
            if (!found) return {};
            if (to == name.size()) return read(std::uint64_t(at) * 2048, size);
            from = to + 1;
        }
    }
};

// ---- other programs ---------------------------------------------------------------------------------------------------------
std::wstring quoted(const std::vector<std::string> &args) {
    std::wstring out;
    for (const auto &a : args) {
        out += out.empty() ? L"\"" : L" \"";
        std::size_t slashes = 0;
        for (const wchar_t c : wide(a)) {
            if (c == L'\\') { ++slashes; continue; }
            out.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
            slashes = 0;
            out += c;
        }
        out.append(slashes * 2, L'\\');
        out += L'"';
    }
    return out;
}

// Everything started here ends with this program, however it ends.
HANDLE job() {
    static const HANDLE j = [] {
        const HANDLE h = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(h, JobObjectExtendedLimitInformation, &info, sizeof info);
        return h;
    }();
    return j;
}

using Environment = std::map<std::wstring, std::wstring, decltype([](const std::wstring &a, const std::wstring &b) { return _wcsicmp(a.c_str(), b.c_str()) < 0; })>;
Environment environment() {
    Environment e;
    wchar_t *const all = GetEnvironmentStringsW();
    for (const wchar_t *p = all; *p; p += wcslen(p) + 1)
        if (const wchar_t *is = wcschr(p + 1, L'=')) e[std::wstring(p, is)] = is + 1;
    FreeEnvironmentStringsW(all);
    return e;
}

// Runs a program without a window. `line` gets every line it prints, `tick` is asked about five times a second and stops it by
// returning false. The exit code, or -1 when it could not be started or was stopped.
int run(const std::vector<std::string> &args, const fs::path &folder, const Environment &e, const std::function<void(const std::string &)> &line,
        const std::function<bool()> &tick) {
    HANDLE from = nullptr, to = nullptr;
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    if (line) {
        if (!CreatePipe(&from, &to, &inherit, 1 << 16)) return -1;
        SetHandleInformation(from, HANDLE_FLAG_INHERIT, 0);
    }
    STARTUPINFOW si{};
    si.cb = sizeof si;
    if (line) si.dwFlags = STARTF_USESTDHANDLES, si.hStdOutput = si.hStdError = to;
    std::wstring block, command = quoted(args);
    for (const auto &[name, value] : e) block += name + L'=' + value + L'\0';
    block += L'\0';
    PROCESS_INFORMATION pi{};
    const BOOL started = CreateProcessW(wide(args[0]).c_str(), command.data(), nullptr, nullptr, line ? TRUE : FALSE,
                                        CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT, block.data(), folder.c_str(), &si, &pi);
    if (to) CloseHandle(to);
    if (!started) {
        if (from) CloseHandle(from);
        return -1;
    }
    AssignProcessToJobObject(job(), pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    std::mutex lock;
    std::vector<std::string> waiting;
    std::thread reader;
    if (line) reader = std::thread([&] {
        std::string rest;
        char part[4096];
        DWORD n = 0;
        while (ReadFile(from, part, sizeof part, &n, nullptr) && n) {
            rest.append(part, n);
            for (std::size_t end; (end = rest.find_first_of("\r\n")) != std::string::npos; rest.erase(0, end + 1)) {
                const std::lock_guard hold(lock);
                if (end) waiting.push_back(rest.substr(0, end));
            }
        }
        const std::lock_guard hold(lock);
        if (!rest.empty()) waiting.push_back(rest);
    });
    const auto pass_on = [&] {
        std::vector<std::string> now;
        { const std::lock_guard hold(lock); now.swap(waiting); }
        for (const auto &l : now) line(l);
    };
    bool stopped = false;
    while (WaitForSingleObject(pi.hProcess, 200) == WAIT_TIMEOUT) {
        if (line) pass_on();
        if (tick && !tick()) {
            stopped = true;
            TerminateJobObject(job(), 1);  // the program and all it started
            break;
        }
    }
    if (reader.joinable()) reader.join();
    if (line) pass_on(), CloseHandle(from);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    return stopped ? -1 : int(code);
}

// ---- the setup --------------------------------------------------------------------------------------------------------------
std::string slashes(const fs::path &p) {
    std::string s = text(p);
    std::replace(s.begin(), s.end(), '\\', '/');
    return s;
}

fs::path tools(const Places &p) { return p.engine / "tools" / "portable"; }

// What the build tools may see: their own folders, Windows itself, and nothing a player installed (the engine's app does the same).
Environment build_environment(const Places &p) {
    Environment e;
    const Environment all = environment();
    for (const wchar_t *name : {L"SystemRoot", L"SystemDrive", L"windir", L"ComSpec", L"PATHEXT", L"TEMP", L"TMP", L"USERNAME", L"USERPROFILE", L"APPDATA",
                                L"LOCALAPPDATA", L"ProgramData", L"ProgramFiles", L"ProgramFiles(x86)", L"ProgramW6432", L"CommonProgramFiles", L"ALLUSERSPROFILE",
                                L"PUBLIC", L"HOMEDRIVE", L"HOMEPATH", L"OS", L"NUMBER_OF_PROCESSORS", L"PROCESSOR_ARCHITECTURE", L"PROCESSOR_IDENTIFIER",
                                L"COMPUTERNAME", L"DriverData", L"PS2_JOBS"})
        if (const auto it = all.find(name); it != all.end()) e.insert(*it);
    std::wstring path;
    for (const char *f : {"llvm-mingw/bin", "cmake/bin", "ninja", "python", "mingit/cmd", "mingit/usr/bin", "busybox"})
        path += (tools(p) / f).make_preferred().wstring() + L";";
    const auto root = all.find(L"SystemRoot");
    e[L"Path"] = path + (root == all.end() ? L"C:\\Windows" : root->second) + L"\\System32";
    return e;
}

// The vector programs, put together from the player's own program with the list in game/vector_programs.txt.
bool vector_programs(const Places &p, const std::string &program, std::string &problem) {
    std::istringstream list(read_file(p.install / "game" / "vector_programs.txt"));
    std::map<int, std::string> images;
    int number = 0, files = 0;
    for (std::string l; std::getline(list, l);) {
        std::istringstream in(l);
        std::string first;
        if (l.empty() || l[0] == '#' || !(in >> first)) continue;
        if (first == "image") {
            std::size_t size = 0;
            in >> number >> std::hex >> size;
            images[number].assign(std::min<std::size_t>(size, 1 << 16), '\0');
        } else if (first == "file") {
            std::string folder, name;
            in >> folder >> name >> number;
            files += write_file(p.engine / "games" / kGame / folder / name, images[number]);
        } else {
            std::size_t place = std::stoul(first, nullptr, 16), at = 0, length = 0;
            in >> std::hex >> at >> length;
            std::string &image = images[number];
            if (place + length > image.size() || at + length > program.size()) { problem = "The list game/vector_programs.txt is damaged. Unpack the download again."; return false; }
            image.replace(place, length, program, at, length);
        }
    }
    if (!files) problem = "The file game/vector_programs.txt is missing. Unpack the download again.";
    return files > 0;
}

fs::path runner(const Places &p) { return p.engine / "build" / (std::string("native-") + kGame) / "ps2run.exe"; }
fs::path stamp(const Places &p) { return p.engine / "build" / "treasure-planet.txt"; }
fs::path unpacked(const Places &p) { return p.data / "disc" / "game.iso"; }
bool is_chd(const fs::path &f) { return _wcsicmp(f.extension().c_str(), L".chd") == 0; }
}  // namespace

std::string text(const fs::path &p) { return narrow(p.wstring()); }
fs::path path(const std::string &s) { return fs::path(wide(s)); }
std::string env(const char *name) {
    const wchar_t *v = _wgetenv(wide(name).c_str());
    return v ? narrow(v) : std::string();
}

Places find_places(const std::string &data_argument) {
    std::wstring me(32768, L'\0');
    me.resize(GetModuleFileNameW(nullptr, me.data(), DWORD(me.size())));
    Places p;
    p.install = fs::path(me).parent_path();
    p.engine = p.install / "engine";
    const std::string given = data_argument.empty() ? env("RECOMPLAUNCHER_DATA") : data_argument;
    p.data = given.empty() ? p.install / "data" : fs::absolute(path(given));
    return p;
}

std::string version() { return RELEASE_VERSION; }

Disc check_disc(const fs::path &file) {
    std::error_code e;
    if (!fs::is_regular_file(file, e)) return {false, false, "There is no file at " + text(file) + "."};
    std::string first(8, '\0');
    std::ifstream(file, std::ios::binary).read(first.data(), 8);
    if (first == "MComprHD") return {true, true, ""};
    if (first.starts_with("PK") || first.starts_with("7z") || first.starts_with("Rar!"))
        return {false, false, "This is a packed archive. Unpack it and choose the .iso or .chd file that is inside."};
    Image image;
    if (!image.open(file)) return {false, false, "This is not a PlayStation 2 disc image. Choose the .iso or .chd file made from your own disc."};
    const std::string start = image.file("SYSTEM.CNF").value_or("");
    const std::size_t two = start.find("BOOT2"), one = start.find("BOOT");
    if (two == std::string::npos)
        return {false, false, one == std::string::npos ? "This disc image holds no PlayStation 2 game." : "This is a PlayStation 1 disc. This version needs the PlayStation 2 game, SCUS-97146."};
    std::string name = start.substr(two, start.find_first_of("\r\n", two) - two);
    name = name.substr(0, name.find(';'));
    name = trim(name.substr(name.find_last_of("\\:/=") + 1));
    if (name != kProgram)
        return {false, false, "This is another game, or the game from another country (its number is " + name + "). This version needs the American PlayStation 2 disc, SCUS-97146."};
    const std::uint64_t size = fs::file_size(file, e);
    if (size < image.whole)
        return {false, false, "This disc image is cut short: " + std::to_string(size >> 20) + " MB of " + std::to_string(image.whole >> 20) + " MB. Copy it again, or make a new one from your disc."};
    if (sha256(image.file(kProgram).value_or("")) != kProgramSha)
        return {false, false, "This is Treasure Planet, but the game's program on it is not the one that was sold (a changed or damaged copy). Use an image made straight from the disc."};
    return {true, false, ""};
}

// ---- options ----------------------------------------------------------------------------------------------------------------
Options read_options(const Places &p) {
    Options o;
    std::istringstream in(read_file(p.data / "options.ini"));
    for (std::string l; std::getline(in, l);) {
        l = l.substr(0, l.find_first_of("#;"));
        const std::size_t is = l.find('=');
        if (is == std::string::npos) continue;
        const std::string name = trim(l.substr(0, is)), value = trim(l.substr(is + 1));
        const bool on = value == "on" || value == "1" || value == "true" || value == "yes";
        if (name == "level_select") o.level_select = on;
        if (name == "all_levels") o.all_levels = on;
        if (name == "skip_logos") o.skip_logos = on;
        if (name == "fullscreen") o.fullscreen = on;
    }
    return o;
}

void write_options(const Places &p, const Options &o) {
    const auto word = [](bool on) { return on ? "on" : "off"; };
    std::ostringstream s;
    s << "# The options of Treasure Planet PS2 Recompiled. Each is on or off.\n"
         "# The picture, the sound and the controller are in keys.ini, and F1 in the game changes them.\n"
         "[options]\n"
         "# The developers' level select instead of the title screen: every level, boss and test place.\n"
      << "level_select = " << word(o.level_select) << "\n# Every level is open on the map.\nall_levels = " << word(o.all_levels)
      << "\n# Straight to the title screen, without the logos and the opening film.\nskip_logos = " << word(o.skip_logos)
      << "\n# The game starts on the whole screen. F11 changes it while you play.\nfullscreen = " << word(o.fullscreen) << "\n";
    if (read_file(p.data / "options.ini") != s.str()) write_file(p.data / "options.ini", s.str());
}

// The settings the game reads itself. Its first line makes the game write its full, explained file around these choices.
void write_first_keys(const Places &p) {
    std::error_code e;
    if (!fs::exists(p.data / "keys.ini", e)) write_file(p.data / "keys.ini", "# written by the app before the first start\nrenderer = pcsx2\nscale = 2\n");
    // A line that is missing means the engine's own choice (its older renderer, 1x). After the first start of 0.1.0 the resolution was gone.
    for (const auto &[name, value] : {std::pair{"renderer", "pcsx2"}, std::pair{"scale", "2"}})
        if (read_key(p, name, "").empty()) write_key(p, name, value);
}
std::string read_key(const Places &p, const std::string &name, const std::string &otherwise) {
    std::istringstream in(read_file(p.data / "keys.ini"));
    std::string found = otherwise;
    for (std::string l; std::getline(in, l);) {
        const std::size_t is = l.find('=');
        if (is != std::string::npos && trim(l)[0] != '#' && trim(l.substr(0, is)) == name) found = trim(l.substr(is + 1));
    }
    return found;
}
void write_key(const Places &p, const std::string &name, const std::string &value) {
    std::istringstream in(read_file(p.data / "keys.ini"));
    std::string out;
    bool there = false;
    for (std::string l; std::getline(in, l);) {
        const std::size_t is = l.find('=');
        if (is != std::string::npos && trim(l)[0] != '#' && trim(l.substr(0, is)) == name) l = l.substr(0, is) + "= " + value, there = true;
        out += trim(l).empty() ? "\n" : l.substr(0, l.find('\r')) + "\n";
    }
    if (!there) out += name + " = " + value + "\n";
    write_file(p.data / "keys.ini", out);
}
fs::path remembered_disc(const Places &p) { return path(trim(read_file(p.data / "disc.txt"))); }
void remember_disc(const Places &p, const fs::path &disc) { write_file(p.data / "disc.txt", text(disc) + "\n"); }

// ---- setup and start --------------------------------------------------------------------------------------------------------
bool built(const Places &p) {
    std::error_code e;
    return trim(read_file(stamp(p))) == version() && fs::exists(runner(p), e);
}

// The player's own folder (C:\Users\Name) is written as ~ in the setup's log, in every spelling the build tools use: players pass logs on.
static std::string without_home(std::string s) {
    static const std::vector<std::string> homes = [] {
        std::vector<std::string> all;
        const std::string home = env("USERPROFILE");
        wchar_t shorter[MAX_PATH]{};
        GetShortPathNameW(path(home).c_str(), shorter, MAX_PATH);
        for (std::string h : {home, narrow(shorter)}) {
            if (h.size() < 4 || h[1] != ':') continue;
            all.push_back(h);
            std::replace(h.begin(), h.end(), '\\', '/');
            all.push_back(h);
            all.push_back("/" + h.substr(0, 1) + h.substr(2));  // /c/Users/Name, as Git's shell writes it
        }
        return all;
    }();
    for (const auto &h : homes)
        for (std::size_t i = 0; i + h.size() <= s.size(); ++i)
            if (!_strnicmp(s.c_str() + i, h.c_str(), h.size()) && (i + h.size() == s.size() || !std::isalnum(static_cast<unsigned char>(s[i + h.size()])))) s.replace(i, h.size(), "~");
    return s;
}

bool setup(const Places &p, const fs::path &disc, const Say &say, std::string &problem) {
    std::error_code e;
    fs::create_directories(p.data / "logs", e);
    std::ofstream log(p.data / "logs" / "setup.txt", std::ios::binary | std::ios::trunc);
    log << "Treasure Planet PS2 Recompiled " << version() << "\ndisc: " << without_home(text(disc)) << "\ninstalled in: " << without_home(text(p.install)) << "\n";
    if (!log) { problem = "Nothing can be written into " + text(p.data) + ". Move the game's folder to a place of your own, like Documents or another drive."; return false; }
    float part = 0;
    std::string words;
    bool wanted = true;
    const auto step = [&](float to, const std::string &t) {
        if (to < part && t == words) return;
        part = std::max(part, to);
        if (t != words) log << "== " << t << "\n" << std::flush;
        words = t;
        wanted = say(part, t) && wanted;
    };
    const std::string folder = text(p.install);
    std::string last, error;
    const auto keep = [&](const std::string &l) {
        log << without_home(l) << "\n" << std::flush;
        if (!trim(l).empty()) last = trim(l);
    };
    const auto failed = [&](const std::string &what) {
        std::string why = error.empty() ? last.empty() ? "" : " The last line was: " + last : " " + error;
        if (!why.empty() && !std::strchr(".!?", why.back())) why += '.';
        problem = wanted ? what + why + (folder.size() > 115 ? " The game's folder has a very long name (" + std::to_string(folder.size()) + " characters), and Windows stops many programs at 260 in all. A shorter one may help, like D:\\Games\\TreasurePlanet." : "") + " The whole log is " + text(p.data / "logs" / "setup.txt") + "."
                         : "The setup was stopped.";
        log << without_home(problem) << "\n";
        return false;
    };

    step(0.f, "Checking your disc");
    const Disc d = check_disc(disc);
    if (!d.good) { problem = d.reason; log << without_home(d.reason) << "\n"; return false; }
    if (folder.find_first_of(";%!") != std::string::npos) { problem = "The build tools can't work in a folder with ; % or ! in its name. Move the game's folder: " + folder; return false; }
    if (fs::space(p.install, e).available < 2'000'000'000ull && !fs::exists(p.engine / "tools" / "portable" / "llvm-mingw", e)) { problem = "Building the game needs 2 GB of free room on the drive with the game's folder: " + folder; log << without_home(problem) << "\n"; return false; }
    if (!fs::exists(p.engine / "scripts" / "port.sh", e)) { problem = "The folder engine is missing beside this program. Unpack the whole download first."; return false; }
    if (built(p)) { remember_disc(p, d.packed ? unpacked(p) : disc); if (!d.packed || fs::exists(unpacked(p), e)) { step(1.f, "Already built"); return true; } }
    // An update is built from nothing: the build goes by the files' dates, and those of an unpacked update can be older than the last build.
    if (const std::string before = trim(read_file(stamp(p))); !before.empty() && before != version()) fs::remove_all(p.engine / "build", e);
    fs::remove(stamp(p), e);

    // 1. The build tools: the engine's own script fetches each from its makers' page and checks its fingerprint.
    step(0.01f, "Looking for the build tools");
    const Environment windows = environment();
    const auto root = windows.find(L"SystemRoot");
    const fs::path powershell = fs::path(root == windows.end() ? L"C:\\Windows" : root->second) / "System32" / "WindowsPowerShell" / "v1.0" / "powershell.exe";
    double done = 0, before = 0, before_all = 0;  // in bytes: the files that are through, and the one on its way
    int code = run({text(powershell), "-NoLogo", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", text((p.engine / "scripts" / "portable.ps1").make_preferred()), "-ForApp"},
                   p.engine, windows, [&](const std::string &l) {
                       double now = 0, all = 0;
                       if (std::sscanf(l.c_str(), "@app download %lf %lf", &now, &all) == 2) {
                           if (now < before) done += before_all;  // the next file has begun
                           before = now, before_all = all;
                           const double mb = (done + now) / 1e6;
                           step(0.01f + 0.44f * float(std::min(1.0, mb / 297)), "Downloading the build tools, once (" + std::to_string(int(mb)) + " of 297 MB)");
                           return;
                       }
                       keep(l);
                       if (l.find("ERROR: ") != std::string::npos) error = trim(l.substr(l.find("ERROR: ") + 7));
                   }, [&] { return wanted = say(part, words) && wanted; });
    if (code) return failed("The build tools could not be fetched.");

    // 2. The graphics and window libraries and the translator.
    const Environment e2 = build_environment(p);
    const std::string bash = text((tools(p) / "mingit" / "usr" / "bin" / "bash.exe").make_preferred());
    const auto ninja_part = [&](const fs::path &where, float from, float to, const std::string &t) {  // reads "[12/114]" at the end of a ninja log
        const std::string s = read_file(where);
        const std::size_t at = s.rfind("\n[");
        int now = 0, all = 0;
        if (at != std::string::npos && std::sscanf(s.c_str() + at + 1, "[%d/%d]", &now, &all) == 2 && all) step(from + (to - from) * float(now) / float(all), t);
        return wanted = say(part, words) && wanted;
    };
    step(0.46f, "Fetching the graphics library and making the translator");
    code = run({bash, slashes(p.engine / "scripts" / "setup.sh"), "--native-only"}, p.engine, e2, keep, [&] { return wanted = say(part, words) && wanted; });
    if (code) return failed("The translator could not be made.");

    // 3. A .chd is unpacked to a plain image once; the game reads that one.
    fs::path image = disc;
    if (d.packed) {
        image = unpacked(p);
        step(0.52f, "Unpacking your disc image");
        fs::create_directories(image.parent_path(), e);
        if (fs::space(image.parent_path(), e).available < 3'000'000'000ull && !fs::exists(image, e)) { problem = "Unpacking the .chd needs 3 GB of free room for " + text(image) + "."; return false; }
        code = run({text((tools(p) / "ninja" / "ninja.exe").make_preferred()), "-C", slashes(p.engine / "build" / "tools"), "chdunpack"}, p.engine, e2, keep, [&] { return wanted = say(part, words) && wanted; });
        if (code) return failed("The unpacker could not be made.");
        const fs::path half = image.parent_path() / "game.part";
        code = run({text((p.engine / "build" / "tools" / "chdunpack.exe").make_preferred()), text(disc), text(half)}, p.engine, e2, keep, [&] { return wanted = say(part, words) && wanted; });
        if (code) { fs::remove(half, e); return failed("Your .chd could not be unpacked."); }
        const Disc inside = check_disc(half);
        if (!inside.good) { fs::remove(half, e); problem = inside.reason; log << without_home(problem) << "\n"; return false; }
        fs::rename(half, image, e);
        if (e) return failed("The unpacked image could not be kept.");
    }

    // 4. The game: translated from the player's disc and compiled.
    step(0.6f, "Translating the game from your disc");
    Image source;
    source.open(image);
    if (!vector_programs(p, source.file(kProgram).value_or(""), problem)) return false;
    const std::string icon = save_icon(source.file("DISK0/SVICON1.ICO").value_or(""));
    if (!icon.empty() && write_file(p.engine / "assets" / "icon.ico", icon) && write_file(p.engine / "build" / "icon.ico", icon))  // the second one for the start window
        fs::last_write_time(p.engine / "host" / "ps2run.rc", fs::file_time_type::clock::now(), e);  // or an update keeps the old icon: the build only looks at this file
    else log << "The icon could not be drawn from the disc, the game keeps ours.\n";
    const fs::path game = p.install / "game", there = p.engine / "games" / kGame / "disc.iso";
    fs::remove(there, e);  // the engine's link to the disc image of an earlier setup
    bool building = false;
    code = run({bash, slashes(p.engine / "scripts" / "port.sh"), kGame, slashes(image), "--native-only", "--no-explore", "--pnach", slashes(game / "options.pnach"),
                "--pnach-section", "Options", "--toggles", slashes(game / "toggles.txt")},
               p.engine, e2, [&](const std::string &l) {
                   keep(l);
                   if (l.starts_with("== [6/6]")) building = true;
               }, [&] {
                   if (!building) return wanted = say(part, words) && wanted;
                   fs::path newest;  // of the logs of the three parts: runtime, renderer, game
                   fs::file_time_type when{};
                   for (const auto &f : fs::directory_iterator(p.engine / "build", e))
                       if (const auto t = fs::last_write_time(f.path() / "ninja.log", e); !e && t > when) when = t, newest = f.path();
                   const std::string name = text(newest.filename());
                   if (name.starts_with("runtime")) return ninja_part(newest / "ninja.log", .64f, .74f, "Building the console's parts");
                   if (name.starts_with("renderer")) return ninja_part(newest / "ninja.log", .74f, .82f, "Building the graphics");
                   if (name == std::string("native-") + kGame) return ninja_part(newest / "ninja.log", .82f, .99f, "Building the game");
                   return wanted = say(part, words) && wanted;
               });
    fs::remove(there, e);  // only a second name for the player's image, but it makes the folder look 2.5 GB bigger than it is
    if (code || !fs::exists(runner(p), e)) return failed("The game could not be built.");
    remember_disc(p, image);
    write_file(stamp(p), version() + "\n");
    step(1.f, "Ready to play");
    return true;
}

int play(const Places &p, fs::path disc, const Options &o, std::string &problem) {
    std::error_code e;
    if (disc.empty()) disc = remembered_disc(p);
    if (is_chd(disc) && fs::exists(unpacked(p), e)) disc = unpacked(p);
    if (const Disc d = check_disc(disc); !d.good) { problem = disc.empty() ? "Choose your disc image first." : d.reason; return 2; }
    const fs::path cache = p.data / "cache", saves = p.data / "saves", made = p.engine / "games" / kGame;
    for (const auto &f : {cache / "live", cache / "shaders", saves}) fs::create_directories(f, e);
    write_first_keys(p);
    // In 0.1.0 the F1 menu could change to the engine's older renderer: the game stood still for 15 seconds, the picture was worse, and the
    // choice stayed. It is put back once; after that a line written by hand counts.
    if (const fs::path once = cache / "renderer.txt"; !fs::exists(once, e)) {
        if (read_key(p, "renderer", "") == "classic") write_key(p, "renderer", "pcsx2");
        write_file(once, "0.1.1 looked here for the older renderer, once.\n");
    }
    std::string words = read_file(made / "patches.txt");
    if (!words.empty() && words.back() != '\n') words += '\n';
    for (const auto &[place, on] : {std::pair{kSelect, o.level_select}, std::pair{kLevels, o.all_levels}, std::pair{kLogos, o.skip_logos}})
        words += std::string("1 ") + place + " 4 " + (on ? "1" : "0") + "\n";  // off is written too: a quick save may come from a start with it on
    write_file(cache / "options.txt", words);
    Environment around = environment();
    around.insert({L"PS2_STICK_SCALE", L"1.33"});
    around.insert({L"PS2_WINDOW_TITLE", L"Treasure Planet"});
    around.insert({L"PS2_GS_CACHE", (cache / "shaders").wstring()});
    // Texture packs, named as PCSX2 names them, go into data/textures. F1 switches them.
    const fs::path textures = p.data / "textures";
    fs::create_directories(textures, e);
    if (fs::recursive_directory_iterator(textures, e) != fs::recursive_directory_iterator()) around.insert({L"PS2_TEX_PACK", textures.wstring()});
    std::vector<std::string> args = {text(runner(p)), text(made / "patched" / kProgram), "--disc", text(disc), o.fullscreen ? "--fullscreen" : "--window", "--game-dir", text(cache / "live"),
                          "--memcard", text(saves / "memory-card.ps2"), "--quick-dir", text(p.data), "--patches", text(cache / "options.txt"),
                          "--widescreen-patches", text(p.install / "game" / "widescreen.txt"), "--no-record"};
    std::istringstream more(env("TREASURE_PLANET_TEST"));  // for tests: more of the engine's options, like --frames 600 --frame-at 500
    for (std::string a; more >> a;) args.push_back(a);
    const int code = run(args, p.engine, around, nullptr, nullptr);
    if (code) problem = "The game stopped with an error (code " + std::to_string(code) + "). Its log is in " + text(p.data / "logs") + ".";
    return code;
}
}  // namespace tp
