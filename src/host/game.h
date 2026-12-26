// A program that runs on its own (docs/BUILDING.md, "Standalone programs"): AMOS's executable under
// the program's name, and beside it one folder, amos-game (in a macOS application Contents/Resources/amos-game):
//
//   game.conf      its name and its program
//   AMOS/          the system files (APSystem, the interpreter's configuration)
//   files/         the program and what it loads: its current folder and START:
//   licenses/
//
// The executable that finds that folder is the player of the program. The bundler makes all this by
// copying what the running AMOS has, so it needs no source, compiler or Python.
#pragma once

#include "host/cxx.h"

#pragma pack(push, 16)
namespace amos::host::game {

// The running executable ("/" separators; empty: not known)
std::string executable();

struct Game {
    std::string name;
    std::string home;       // its AMOS tree, that can be written to
    std::string program;    // the program's file
};

// Is this executable a game's?
bool is_game();
// The game's files where they can be written to: where they are, or (a macOS application, a folder that is
// write-protected) a copy for the user, which a new version of the game brings up to date but for what the
// game wrote. Its settings and disks are its own. False: message says why
bool open(Game &game, std::string &message);

// The AMOS trees: the one installed, and the one it runs in (its configuration is the user's)
void set_trees(const std::string &installed, const std::string &running);

struct Request {
    std::string program;    // a file
    std::string name;       // empty: the program's
    std::string data;       // a folder whose files go with the program (empty: none)
    std::string out;        // the folder the game is made in
};

// The name a program gets if none is said; is it one a file can have on every system?
std::string name_of(const std::string &program);
bool valid_name(const std::string &name);
// The game made: made is its folder (macOS: the application), notes what to know of it, a line each.
// One made before by this is replaced; nothing else ever is. False: message says why
bool make(const Request &request, std::string &made, std::string &notes, std::string &message);

} // namespace amos::host::game
#pragma pack(pop)
