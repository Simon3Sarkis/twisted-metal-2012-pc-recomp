Twisted Metal 1.0.1 - Steam Deck and Linux
==========================================

The PlayStation 3 game Twisted Metal (2012) as a native Linux program. It is made on your Steam Deck or Linux PC, once, from
your own copy of the game. You need your own copy: no game files are included. No Windows, no Wine or Proton, no password.

The guide with pictures: "Twisted Metal - Steam Deck and Linux - Guide.pdf" (French and Spanish: folder guide). In short:

1. Steam Deck: hold the power button, "Switch to Desktop".
2. Put everything into one folder, in any order:
     Needed     this download, unpacked
     Needed     your copy of the game, the edition for the USA (BCUS98106): a decrypted .iso, or a folder with PS3_GAME
     Needed     RPCS3 for Linux (.AppImage, from rpcs3.net). It decrypts the game once. This program has no keys
     Needed     the PS3 system software (PS3UPDAT.PUP, from playstation.com), if your RPCS3 does not have it yet
     Optional   update 1.06: its five packages (.pkg)
   "Get what is missing" downloads RPCS3, the system software and the update from their makers. The game never.
3. Double click "Install Twisted Metal" (another Linux: right click on "Install Twisted Metal.sh", Run as a Program).
4. Press INSTALL. 15 to 20 minutes on a Steam Deck. It can be stopped and goes on from there.
5. Play: in Steam under Non-Steam, or in the menu of the desktop.

What it needs
- Linux for 64 bit PCs with glibc 2.38 or newer (SteamOS 3.7, Ubuntu 24.04, Fedora 39, Debian 13 or newer), a processor with
  AVX2 (Intel from 2013, AMD from 2015), 8 GB of memory, a graphics card with Vulkan 1.3. Tried on a Steam Deck. On
  Ubuntu 24.04 only the installation, the menus and the films were tried, without a graphics card: reports are welcome.
- 17 GB of free space for an .iso. If your copy is a folder on the same drive, 4 GB: the files are not copied twice.

Good to know
- A new version, or the add-on that was made on a PC before: start this setup, it finds the installed game and goes on with it.
  Saved games and settings stay.
- The game is in the folder TwistedMetal in your home folder; saved games and settings in "player" there.
- Repair: start the setup again and press REPAIR.
- To remove it: delete that folder, the entry in Steam, and .local/share/applications/twisted-metal.desktop.
- It goes online only when you press DOWNLOAD. It sends nothing about you.
- Never pass on the installed folder: it contains the game.

Without a window:  setup/setup.sh --install --folder FOLDER [--to FOLDER] [--download] [--update-no]     more: setup/setup.sh --help
Licences: licenses/READ-ME-FIRST.txt. A fan project: it has nothing to do with Sony or Valve and is not approved by them.
