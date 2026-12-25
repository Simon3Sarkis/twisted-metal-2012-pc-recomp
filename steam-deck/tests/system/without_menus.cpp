// The system tests have no game, so the port's pages in the game's menus (game_menus.cpp, with the launcher's settings behind them) stay out: files are read as they are. They have their own tests: tests/menus
#include "game_menus.h"
namespace tmx::rt::menus { bool file(const std::string&, std::wstring&) { return false; } }
