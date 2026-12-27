// The kit's game.txt in short: Twisted Metal is older than that file. Only what the parts taken from the kit ask for (new_version.cpp, new_version_menu.cpp)
#pragma once
#include <string>
namespace tmx {
struct GameFile { std::string title, version, page; };
inline constexpr char kReleasePage[] = "Simon3Sarkis/twisted-metal-2012-pc-recomp";      // OWNER/NAME of the page with the releases. It is never renamed: installed games ask there
inline const GameFile& game_file() { static const GameFile g{ "Twisted Metal",
#include "../../launcher/src/version.inc"
    , kReleasePage }; return g; }
}
