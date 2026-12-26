// Programs that run on their own (host/game.h): the player's side, and the bundler.
// Compiled without the guest's -fpack-struct=2 (std::filesystem has the C++ library's layout).
#include "host/game.h"
#include "host/devices.h"
#include "main/extension_tables.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <set>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#if defined(_WIN32)
#include "host/windows_platform.h"
#define setenv amos::host::windows::environment_set
#else
#include <unistd.h>
#endif
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;
#endif

namespace amos::source {
const uint8_t *skip_token(uint16_t t, const uint8_t *a);        // core/source.cpp
}

namespace amos::host::game {
namespace fs = std::filesystem;
namespace {

constexpr char Folder[] = "amos-game", Settings[] = "game.conf";
std::string installed_tree, running_tree;

// ---- paths and files (UTF-8, "/") ----------------------------------------------------

fs::path path_of(const std::string &s)
{
    return fs::path(std::u8string(reinterpret_cast<const char8_t *>(s.data()), s.size()));
}
std::string text_of(const fs::path &p)
{
    std::u8string s = p.generic_u8string();
    return std::string(reinterpret_cast<const char *>(s.data()), s.size());
}
std::string lower(std::string s)
{
    for (char &c : s)
        if (c >= 'A' && c <= 'Z')
            c = char(c + 'a' - 'A');
    return s;
}

FILE *file(const fs::path &p, bool write)
{
#if defined(_WIN32)
    return _wfopen(p.c_str(), write ? L"wb" : L"rb");
#else
    return fopen(p.c_str(), write ? "wb" : "rb");
#endif
}
bool read(const fs::path &p, std::string &to)
{
    FILE *f = file(p, false);
    if (!f)
        return false;
    to.clear();
    char buffer[16384];
    while (size_t n = fread(buffer, 1, sizeof buffer, f))
        to.append(buffer, n);
    bool good = !ferror(f);
    fclose(f);
    return good;
}
bool write(const fs::path &p, const std::string &text)
{
    FILE *f = file(p, true);
    if (!f)
        return false;
    bool good = fwrite(text.data(), 1, text.size(), f) == text.size();
    return fclose(f) == 0 && good;
}

bool is_file(const fs::path &p) { std::error_code e; return fs::is_regular_file(p, e); }
bool is_folder(const fs::path &p) { std::error_code e; return fs::is_directory(p, e); }

// A folder made before by this (its settings are where this puts them)
bool is_made(const fs::path &p)
{
    return is_file(p / Folder / Settings) || is_file(p / "Contents/Resources" / Folder / Settings);
}

bool copy(const fs::path &from, const fs::path &to, std::string &message)
{
    std::error_code e;
    fs::create_directories(to.parent_path(), e);
    // (MinGW's copy_file does not overwrite, whatever it is told)
    fs::remove(to, e);
    e.clear();
    fs::copy_file(from, to, e);
    if (e) {
        message = "cannot copy " + text_of(from) + ": " + e.message();
        return false;
    }
    // (a file of an installed AMOS may be write-protected: the copy is not)
    fs::permissions(to, fs::perms::owner_write, fs::perm_options::add, e);
    e.clear();
    fs::file_time_type time = fs::last_write_time(from, e);
    if (!e)
        fs::last_write_time(to, time, e);
    return true;
}

// ---- the player ------------------------------------------------------------------------

fs::path game_folder()
{
    std::string exe = executable();
    if (exe.empty())
        return {};
    fs::path beside = path_of(exe).parent_path();
#if defined(__APPLE__)
    if (is_file(beside.parent_path() / "Resources" / Folder / Settings))
        return beside.parent_path() / "Resources" / Folder;
#endif
    return is_file(beside / Folder / Settings) ? beside / Folder : fs::path{};
}

std::map<std::string, std::string> settings(const std::string &text)
{
    std::map<std::string, std::string> all;
    for (size_t at = 0; at < text.size();) {
        size_t end = std::min(text.find('\n', at), text.size());
        std::string line = text.substr(at, end - at);
        at = end + 1;
        size_t eq = line.find('=');
        if (eq == std::string::npos || line[0] == '#')
            continue;
        auto trim = [](const std::string &s) {
            size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
            return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
        };
        all[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    return all;
}

// (tried: the permissions do not say it on Windows, nor on a write-protected disk)
bool can_write(const fs::path &folder)
{
    fs::path probe = folder / ".amos-write-test";
    FILE *f = file(probe, true);
    if (!f)
        return false;
    fclose(f);
    std::error_code e;
    fs::remove(probe, e);
    return true;
}

fs::path user_folder(const std::string &name)
{
#if defined(_WIN32)
    char *amos = windows::user_data_directory();    // (AMOS's own, in the user's local data)
    fs::path local = amos ? path_of(amos).parent_path() : fs::path{};
    free(amos);
    return local.empty() ? local : local / "AMOS Games" / path_of(name);
#elif defined(__APPLE__)
    const char *home = getenv("HOME");
    return home && *home ? path_of(home) / "Library/Application Support/AMOS Games" / path_of(name) : fs::path{};
#else
    const char *data = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    if (data && *data == '/')
        return path_of(data) / "amos-games" / path_of(name);
    return home && *home ? path_of(home) / ".local/share/amos-games" / path_of(name) : fs::path{};
#endif
}

// What a file is, to see if it changed: its size and date
std::string stamp(const fs::path &p)
{
    std::error_code e;
    auto size = fs::file_size(p, e);
    if (e)
        return "";
    auto time = fs::last_write_time(p, e);
    return e ? "" : std::to_string(size) + " " + std::to_string(int64_t(time.time_since_epoch().count()));
}

// The game's files copied to the user's folder. copied.txt has the stamp of each as it was copied: a file of
// the game that is still the same is left as the game made it (written or deleted), one that a new version of
// the game brings replaces the old one, unless the game wrote it.
bool bring_up_to_date(const fs::path &from, const fs::path &to, std::string &message)
{
    std::error_code e;
    fs::create_directories(to, e);
    std::map<std::string, std::string> before, now;     // a file: its stamp
    std::string text;
    if (read(to / "copied.txt", text))
        for (size_t at = 0; at < text.size();) {
            size_t end = std::min(text.find('\n', at), text.size()), tab = text.find('\t', at);
            if (tab < end)
                before[text.substr(tab + 1, end - tab - 1)] = text.substr(at, tab - at);
            at = end + 1;
        }
    e.clear();
    fs::recursive_directory_iterator i(from, e), end;
    for (; !e && i != end; i.increment(e)) {
        // (an empty folder too: the game may write in it)
        if (i->is_directory(e))
            fs::create_directories(to / i->path().lexically_relative(from), e);
        if (e || !i->is_regular_file(e))
            continue;
        std::string relative = text_of(i->path().lexically_relative(from)), is = stamp(i->path());
        fs::path target = to / path_of(relative);
        auto old = before.find(relative);
        now[relative] = is;
        if (old != before.end() && old->second == is)
            continue;
        if (is_file(target) && (old == before.end() || stamp(target) != old->second))
            continue;
        // (complete or not there, if it is stopped: another name first)
        fs::path part = target;
        part += ".amos-new";
        if (!copy(i->path(), part, message))
            return false;
        fs::rename(part, target, e);
        if (e)
            break;
    }
    if (e) {
        message = "cannot prepare " + text_of(to) + ": " + e.message();
        return false;
    }
    if (now != before) {
        std::string list;
        for (const auto &f : now)
            list += f.second + "\t" + f.first + "\n";
        if (!write(to / "copied.txt", list)) {
            message = "cannot write in " + text_of(to);
            return false;
        }
    }
    return true;
}

// ---- the extensions of a program ----------------------------------------------------------
//
// A program says an extension's command by the extension's slot and the command's place in its table, nothing
// else: in another setup the same program calls other commands. So the slots the programs of a game use are
// checked, and written into its settings.

constexpr uint16_t TkExt = 0x004E, TkProc = 0x0376, TkEndProc = 0x0390;
constexpr uint8_t Locked = 0x20, Compiled = 0x10;       // a procedure's flags
constexpr int Slots = 26, FirstSlotMessage = 16;        // (the interpreter's configuration)

uint32_t be16(const uint8_t *p) { return uint32_t(p[0]) << 8 | p[1]; }
uint32_t be32(const uint8_t *p) { return be16(p) << 16 | be16(p + 2); }

using Command = std::pair<int, int>;                    // the slot, the offset

// The lines of a locked procedure decoded (as the verifier's ProCode): from the line after its Procedure
void unlock(std::vector<std::vector<uint8_t>> &lines, size_t first)
{
    const std::vector<uint8_t> &head = lines[first];
    uint32_t size = be32(&head[4]), step2 = be16(&head[8]), step = 1;
    uint32_t key = ((size << 8 | size >> 24) & 0xFFFFFF00) | head[11];
    for (size_t n = first + 1; n < lines.size(); n++) {
        std::vector<uint8_t> &line = lines[n];
        for (size_t i = 4; i + 1 < line.size(); i += 2) {
            line[i] ^= uint8_t(key >> 8);
            line[i + 1] ^= uint8_t(key);
            key = (key & 0xFFFF0000) | ((key + step) & 0xFFFF);
            step = (step + step2) & 0xFFFF;
            key = key >> 1 | key << 31;
        }
        if (line.size() >= 4 && be16(&line[2]) == TkEndProc)
            break;
    }
}

// The extensions' commands a program uses; false: not a program
bool commands_used(const std::string &program, std::set<Command> &found, bool &compiled)
{
    const uint8_t *data = reinterpret_cast<const uint8_t *>(program.data());
    if (program.size() < 20 || memcmp(data, "AMOS ", 5))
        return false;
    size_t size = be32(data + 16);
    if (size > program.size() - 20)
        return false;
    std::vector<std::vector<uint8_t>> lines;
    const uint8_t *code = data + 20;
    for (size_t at = 0; at < size && code[at];) {
        size_t length = std::min(size_t(code[at]) * 2, size - at);
        lines.emplace_back(code + at, code + at + length);
        at += length;
    }
    for (size_t n = 0; n < lines.size(); n++) {
        if (lines[n].size() >= 14 && be16(&lines[n][2]) == TkProc) {
            compiled |= (lines[n][10] & Compiled) != 0;
            if (lines[n][10] & Locked)
                unlock(lines, n);
        }
        // (a few bytes more: a token's data is looked at before its length is known)
        std::vector<uint8_t> line = lines[n];
        size_t length = line.size();
        line.resize(length + 16);
        for (size_t at = 2; at + 1 < length;) {
            uint16_t token = uint16_t(be16(&line[at]));
            at += 2;
            if (!token)
                break;
            if (token == TkExt)
                found.insert({line[at], int(be16(&line[at + 2]))});
            const uint8_t *next = source::skip_token(token, &line[at]);
            if (next < &line[at] || size_t(next - line.data()) > length)
                break;
            at = size_t(next - line.data());
        }
    }
    return true;
}

// The commands of an extension linked in: their places in its table and their names; empty: it is not here
std::map<int, std::string> commands_of(const std::string &file)
{
    std::map<int, std::string> all;
    const uint8_t *image = boot::extension_image(file.c_str());
    if (!image)
        return all;
    // (after the sizes, and "AP20" if it is an AMOSPro 2 library: the sizes of the routines, the table)
    const uint8_t *table = image + (memcmp(image + 18, "AP20", 4) ? 18 : 22) + be32(image);
    std::string base;
    int at = 0;
    do {
        const uint8_t *p = table + at + 4;
        std::string name;
        bool more = p[0] < 0x80 || p[0] > 0x9F;         // (else it has the name of the one before it)
        do
            name += char(*p & 0x7F);
        while (int8_t(*p++) >= 0);
        if (more)
            base = name[0] == '!' ? name.substr(1) : name;
        all[at] = base;
        while (int8_t(*p++) >= 0)
            ;
        at = int(p - table);
        at += at & 1;
    } while (be16(table + at));
    return all;
}

// The files the interpreter's configuration has for the slots
std::vector<std::string> configured()
{
    std::vector<std::string> slots(Slots + 1);
    std::string data;
    if (!read(path_of(running_tree) / "AMOSPro_Interpreter_Config", data) || data.size() < 16 || data.compare(0, 4, "PId1"))
        return slots;
    const uint8_t *p = reinterpret_cast<const uint8_t *>(data.data());
    size_t at = 8 + size_t(be32(p + 4));
    if (at + 9 > data.size() || data.compare(at, 4, "PIt1"))
        return slots;
    at += 9;            // (the texts after their first byte: a length, the text, a 0)
    for (int n = 1; at < data.size() && p[at] != 0xFF; n++) {
        size_t length = p[at];
        if (at + 1 + length > data.size())
            break;
        if (n >= FirstSlotMessage && n < FirstSlotMessage + Slots) {
            std::string file = data.substr(at + 1, length);
            file = file.substr(0, file.find(' '));
            slots[size_t(n - FirstSlotMessage + 1)] = file.substr(file.find_last_of(":/") + 1);
        }
        at += length + 2;
    }
    return slots;
}

// The programs in the folder checked: the slots they use, with their extensions
bool check(const fs::path &files, std::map<int, std::string> &pinned, std::string &notes, std::string &message)
{
    std::vector<fs::path> programs;
    std::error_code e;
    for (fs::recursive_directory_iterator i(files, e), end; !e && i != end; i.increment(e))
        if (lower(text_of(i->path().extension())) == ".amos" && is_file(i->path()))
            programs.push_back(i->path());
    std::sort(programs.begin(), programs.end());
    std::map<Command, std::string> commands;            // the first program that uses it
    for (const fs::path &p : programs) {
        std::string name = text_of(p.lexically_relative(files)), program;
        std::set<Command> found;
        bool compiled = false;
        if (!read(p, program) || !commands_used(program, found, compiled)) {
            notes += name + ": not an AMOS program, copied as it is\n";
            continue;
        }
        if (compiled)
            notes += name + ": a compiled procedure (68000 code) does not run on this computer\n";
        for (const Command &c : found)
            commands.insert({c, name});
    }
    std::vector<std::string> slots = configured();
    for (int slot = 1; slot <= Slots; slot++)
        if (const char *said = devices::extension_file(unsigned(slot)))
            slots[size_t(slot)] = said;
    for (const auto &[command, program] : commands) {
        auto [slot, offset] = command;
        std::string file = slot >= 1 && slot <= Slots ? slots[size_t(slot)] : "";
        std::map<int, std::string> table = commands_of(file);
        auto known = table.find(offset);
        if (known == table.end()) {
            message = program + ": " +
                      (file.empty() ? "slot " + std::to_string(slot) + " has no extension"
                       : table.empty() ? file + " (slot " + std::to_string(slot) + ") is not in this AMOS"
                                       : file + " in slot " + std::to_string(slot) + " has no command " + std::to_string(offset));
            // which one has all the commands used in that slot?
            for (int n = 0; const char *other = boot::extension_name(n); n++) {
                std::map<int, std::string> its = commands_of(other);
                bool all = true;
                for (const auto &c : commands)
                    all = all && (c.first.first != slot || its.count(c.first.second));
                if (all)
                    message += std::string("; ") + other + " has them all: --extension " + std::to_string(slot) + "=" + other;
            }
            return false;
        }
        pinned[slot] = file;
        if (!boot::extension_implements(file.c_str(), uint16_t(offset)))
            notes += program + ": " + known->second + " (" + file + ") is not implemented yet: it raises an error\n";
    }
    return true;
}

// The program's settings (NAME.amos.conf) with these slots
std::string profile_with(const std::string &profile, const std::map<int, std::string> &slots)
{
    std::string out;
    bool ours = false;
    for (size_t at = 0; at < profile.size();) {
        size_t end = std::min(profile.find('\n', at), profile.size());
        std::string line = profile.substr(at, end - at);
        at = end + 1;
        size_t first = line.find_first_not_of(" \t");
        if (first != std::string::npos && line[first] == '[')
            ours = lower(line).find("[extensions]") != std::string::npos;
        if (!ours)
            out += line + "\n";
    }
    while (out.size() >= 2 && out.compare(out.size() - 2, 2, "\n\n") == 0)
        out.pop_back();
    if (!slots.empty()) {
        out += out.empty() ? "[extensions]\n" : "\n[extensions]\n";
        for (const auto &s : slots)
            out += std::to_string(s.first) + " = " + s.second + "\n";
    }
    return out;
}

// ---- the bundler -----------------------------------------------------------------------------

// The files of the data folder. Not taken: hidden ones, games made by this (the folder they are made in may be
// the program's), links to folders (they may lead anywhere)
bool copy_data(const fs::path &from, const fs::path &to, std::string &notes, std::string &message)
{
    std::error_code e;
    fs::recursive_directory_iterator i(from, e), end;
    for (; !e && i != end; i.increment(e)) {
        std::error_code ignored;
        const fs::path &p = i->path();
        if (text_of(p.filename())[0] == '.' || (i->is_directory(ignored) && is_made(p))) {
            i.disable_recursion_pending();
            continue;
        }
        if (i->is_directory(ignored)) {
            if (i->is_symlink(ignored))
                notes += text_of(p) + ": a link to a folder, not copied\n";
            else
                fs::create_directories(to / p.lexically_relative(from), ignored);
        } else if (i->is_regular_file(ignored)) {
            if (!copy(p, to / p.lexically_relative(from), message))
                return false;
        }
    }
    if (e)
        message = "cannot read " + text_of(from) + ": " + e.message();
    return !e;
}

// The system files a program needs: not the tools, the compiler, icons, other authors' files, nor what the
// user recorded in the editor
bool system_file(const std::string &relative)
{
    std::string name = lower(relative.substr(relative.rfind('/') + 1));
    auto ends = [&name](const char *with) {
        size_t n = strlen(with);
        return name.size() >= n && name.compare(name.size() - n, n, with) == 0;
    };
    return !(ends(".info") || ends(".uaem") || ends(".bak") || ends(".lib") || ends(".library") || name == "apcmp" ||
             name == "amospro_editor_macros" || name.find("compiler") != std::string::npos || name.compare(0, 7, "header_") == 0);
}

bool copy_system(const fs::path &to, std::string &message)
{
    fs::path from = path_of(installed_tree) / "APSystem";
    std::error_code e;
    fs::recursive_directory_iterator i(from, e), end;
    for (; !e && i != end; i.increment(e)) {
        std::error_code ignored;
        fs::path relative = i->path().lexically_relative(from);
        if (i->is_regular_file(ignored) && system_file(text_of(relative)))
            if (!copy(i->path(), to / "APSystem" / relative, message))
                return false;
    }
    if (e) {
        message = "cannot read " + text_of(from) + ": " + e.message();
        return false;
    }
    return copy(path_of(running_tree) / "AMOSPro_Interpreter_Config", to / "AMOSPro_Interpreter_Config", message);
}

void copy_licenses(const fs::path &beside, const fs::path &to)
{
    std::string ignored;
    std::error_code e;
    for (const char *name : {"LICENSE.txt", "SDL2-LICENSE.txt", "NOTICE.txt"})
        if (is_file(beside / name))
            copy(beside / name, to / name, ignored);
    for (const fs::path &folder : {beside / "licenses", beside.parent_path() / "Resources/licenses",
                                   beside.parent_path() / "share/doc/amos", path_of(installed_tree).parent_path() / "licenses"})
        for (fs::recursive_directory_iterator i(folder, e), end; !e && i != end; i.increment(e))
            if (is_file(i->path()))
                copy(i->path(), to / i->path().lexically_relative(folder), ignored);
}

#if defined(__APPLE__)
std::string xml(const std::string &s)
{
    std::string out;
    for (char c : s)
        out += c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : std::string(1, c);
    return out;
}

std::string property_list(const std::string &name, bool icon)
{
    std::string id;
    for (char c : lower(name))
        id += (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? c : '-';
    std::string text = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                       "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
                       "<plist version=\"1.0\">\n<dict>\n";
    auto add = [&text](const char *key, const std::string &value) {
        text += std::string("\t<key>") + key + "</key>\n\t<string>" + xml(value) + "</string>\n";
    };
    add("CFBundleIdentifier", "amos.game." + id);
    add("CFBundleName", name);
    add("CFBundleDisplayName", name);
    add("CFBundleExecutable", name);
    add("CFBundlePackageType", "APPL");
    add("CFBundleShortVersionString", "1.0");
    add("CFBundleVersion", "1");
    add("LSMinimumSystemVersion", "11.0");
    if (icon)
        add("CFBundleIconFile", "amos.icns");
    return text + "\t<key>NSHighResolutionCapable</key>\n\t<true/>\n</dict>\n</plist>\n";
}

// The application signed again, for this computer: the signature it was copied with is of other files
bool sign(const fs::path &application)
{
    std::string path = text_of(application);
    char *arguments[] = {const_cast<char *>("/usr/bin/codesign"), const_cast<char *>("--force"), const_cast<char *>("--sign"),
                         const_cast<char *>("-"), const_cast<char *>("--timestamp=none"), path.data(), nullptr};
    pid_t child;
    int status = 0;
    return posix_spawn(&child, arguments[0], nullptr, nullptr, arguments, environ) == 0 && waitpid(child, &status, 0) == child &&
           WIFEXITED(status) && WEXITSTATUS(status) == 0;
}
#endif

} // namespace

std::string executable()
{
#if defined(_WIN32)
    char *path = windows::executable_path();
    std::string result = path ? path : "";
    free(path);
    return result;
#elif defined(__APPLE__)
    char path[4096];
    uint32_t size = sizeof path;
    if (_NSGetExecutablePath(path, &size) != 0)
        return "";
    char *real = realpath(path, nullptr);
    std::string result = real ? real : path;
    free(real);
    return result;
#else
    char path[4096];
    ssize_t n = readlink("/proc/self/exe", path, sizeof path);
    return n > 0 && size_t(n) < sizeof path ? std::string(path, size_t(n)) : "";
#endif
}

bool is_game() { return !game_folder().empty(); }

bool open(Game &game, std::string &message)
{
    fs::path folder = game_folder(), root = folder;
    std::string text;
    if (folder.empty() || !read(folder / Settings, text)) {
        message = "no " + std::string(Settings);
        return false;
    }
    std::map<std::string, std::string> its = settings(text);
    game.name = its["name"];
    std::string program = its["program"];
    if (!valid_name(game.name) || program.empty() || !is_file(folder / "files" / path_of(program))) {
        message = text_of(folder / Settings) + " does not name the game and its program";
        return false;
    }
#if defined(__APPLE__)
    // (a signed application is not written to)
    const bool in_place = text_of(folder).find(".app/Contents/") == std::string::npos && can_write(folder);
#else
    const bool in_place = can_write(folder);
#endif
    if (!in_place) {
        root = user_folder(game.name);
        if (root.empty()) {
            message = "no folder for the game's files";
            return false;
        }
        if (!bring_up_to_date(folder, root, message))
            return false;
    }
    game.home = text_of(root / "AMOS");
    game.program = text_of(root / "files" / path_of(program));
    if (!is_folder(root / "AMOS/APSystem")) {
        message = "no system files in " + game.home;
        return false;
    }
    setenv("AMOS_CONFIG", text_of(root / "amos.conf").c_str(), 0);
    setenv("AMOS_DEVICES", text_of(root / "devices").c_str(), 0);
    return true;
}

void set_trees(const std::string &installed, const std::string &running)
{
    installed_tree = installed;
    running_tree = running;
}

std::string name_of(const std::string &program) { return text_of(path_of(program).stem()); }

bool valid_name(const std::string &name)
{
    if (name.empty() || name.size() > 64 || name[0] == '.' || name[0] == ' ' || name[0] == '-' || name.back() == '.' ||
        name.back() == ' ' || lower(name) == Folder || lower(name) == "sdl2")
        return false;
    for (char c : name)
        if (uint8_t(c) < 32 || c == 127 || strchr("/\\:*?\"<>|", c))
            return false;
    // (Windows's devices)
    std::string device = lower(name.substr(0, name.find('.')));
    if (device == "con" || device == "prn" || device == "aux" || device == "nul")
        return false;
    return !(device.size() == 4 && (device.compare(0, 3, "com") == 0 || device.compare(0, 3, "lpt") == 0) && device[3] >= '0' && device[3] <= '9');
}

bool make(const Request &request, std::string &made, std::string &notes, std::string &message)
{
    std::error_code e;
    if (is_game()) {
        message = "a game cannot make another one";
        return false;
    }
    const fs::path program = path_of(request.program), out = path_of(request.out), exe = path_of(executable());
    if (!is_file(program)) {
        message = request.program + ": no such program";
        return false;
    }
    std::string text;
    std::set<Command> ignored;
    bool compiled;
    if (!read(program, text) || !commands_used(text, ignored, compiled)) {
        message = request.program + " is not an AMOS program";
        return false;
    }
    const std::string name = request.name.empty() ? name_of(request.program) : request.name;
    if (!valid_name(name)) {
        message = "\"" + name + "\" cannot be a game's name";
        return false;
    }
    if (!request.data.empty() && !is_folder(path_of(request.data))) {
        message = request.data + ": no such folder";
        return false;
    }
    if (exe.empty() || installed_tree.empty()) {
        message = "AMOS's own files are not found";
        return false;
    }
    fs::create_directories(out, e);
    if (!is_folder(out)) {
        message = "cannot make " + request.out;
        return false;
    }
#if defined(__APPLE__)
    const fs::path target = out / path_of(name + ".app");
#else
    const fs::path target = out / path_of(name);
#endif
    if (fs::exists(fs::symlink_status(target, e)) && !is_made(target)) {
        message = text_of(target) + " is there already and is not a game made by AMOS: it is left alone";
        return false;
    }

    // made under another name, and put in place when it is complete
    // (a hidden one: the data may be copied from the folder it is made in)
    const fs::path stage = out / path_of(".amos-making-" + text_of(target.filename()));
    e.clear();
    fs::remove_all(stage, e);
#if defined(__APPLE__)
    const fs::path binary = stage / "Contents/MacOS" / path_of(name), folder = stage / "Contents/Resources" / Folder;
#elif defined(_WIN32)
    const fs::path binary = stage / path_of(name + ".exe"), folder = stage / Folder;
#else
    const fs::path binary = stage / path_of(name), folder = stage / Folder;
#endif
    const fs::path files = folder / "files", its_program = files / program.filename();
    auto build = [&] {
        fs::create_directories(files, e);
        if (!request.data.empty() && !copy_data(path_of(request.data), files, notes, message))
            return false;
        // (the program is not one of the data's, or another file has its name)
        std::string there;
        if (is_file(its_program) && read(its_program, there) && there != text) {
            message = text_of(program.filename()) + " is in the data folder too, and is another program";
            return false;
        }
        if (!copy(program, its_program, message))
            return false;
        std::map<int, std::string> slots;
        if (!check(files, slots, notes, message))
            return false;
        const std::string stem = text_of(program.stem()) + ".amos.conf";
        std::string profile;
        if (!read(files / path_of(stem), profile))
            read(program.parent_path() / path_of(stem), profile);
        profile = profile_with(profile, slots);
        if (!profile.empty() && !write(files / path_of(stem), profile)) {
            message = "cannot write " + stem;
            return false;
        }
        if (!write(folder / Settings, "# Made by AMOS Professional\nname = " + name + "\nprogram = " + text_of(program.filename()) + "\n")) {
            message = "cannot write " + std::string(Settings);
            return false;
        }
        if (!copy_system(folder / "AMOS", message) || !copy(exe, binary, message))
            return false;
        fs::permissions(binary, fs::perms(0755), e);
        copy_licenses(exe.parent_path(), folder / "licenses");
#if defined(_WIN32)
        if (is_file(exe.parent_path() / "SDL2.dll")) {
            if (!copy(exe.parent_path() / "SDL2.dll", stage / "SDL2.dll", message))
                return false;
        } else {
            notes += "SDL2.dll is not beside AMOS: put it beside the game\n";
        }
#elif defined(__APPLE__)
        const fs::path contents = exe.parent_path().parent_path(), framework = contents / "Frameworks/SDL2.framework";
        if (is_folder(framework)) {
            fs::create_directories(stage / "Contents/Frameworks", e);
            fs::copy(framework, stage / "Contents/Frameworks/SDL2.framework",
                     fs::copy_options::recursive | fs::copy_options::copy_symlinks, e);
            if (e) {
                message = "cannot copy SDL2: " + e.message();
                return false;
            }
        } else {
            notes += "SDL2 is not in this AMOS's application: the game needs one installed\n";
        }
        const bool icon = is_file(contents / "Resources/amos.icns");
        if (icon && !copy(contents / "Resources/amos.icns", stage / "Contents/Resources/amos.icns", message))
            return false;
        if (!write(stage / "Contents/Info.plist", property_list(name, icon))) {
            message = "cannot write Info.plist";
            return false;
        }
        if (!sign(stage)) {
            message = "codesign could not sign the application";
            return false;
        }
#else
        notes += "the computer it runs on needs SDL2 (Debian, Ubuntu: libsdl2-2.0-0)\n";
#endif
        // the old one, if there is one, out of the way until the new one is in its place
        const fs::path old = out / path_of(".amos-old-" + text_of(target.filename()));
        fs::remove_all(old, e);
        e.clear();
        const bool replaces = fs::exists(target, e);
        if (replaces)
            fs::rename(target, old, e);
        if (!e)
            fs::rename(stage, target, e);
        if (e) {
            message = "cannot put " + text_of(target) + " in place: " + e.message();
            std::error_code back;
            if (replaces && !fs::exists(target, back))
                fs::rename(old, target, back);
            return false;
        }
        fs::remove_all(old, e);
        return true;
    };
    const bool good = build();
    if (good)
        made = text_of(target);
    else
        fs::remove_all(stage, e);
    return good;
}

} // namespace amos::host::game
