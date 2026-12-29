Twisted Metal 1.0.4 - Steam Deck and Linux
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
   Only the game has to come from you: the setup gets the rest from its makers when you press INSTALL. The game never.
3. Double click "Install Twisted Metal" (another Linux: right click on "Install Twisted Metal.sh", Run as a Program).
4. Press INSTALL. 15 to 20 minutes on a Steam Deck. It can be stopped and goes on from there.
5. Play: in Steam under Non-Steam, or in the menu of the desktop.

What it needs
- Linux for 64 bit PCs with glibc 2.38 or newer (SteamOS 3.7, Ubuntu 24.04, Fedora 39, Debian 13 or newer), a processor with
  AVX2 (Intel from 2013, AMD from 2015), 8 GB of memory, a graphics card with Vulkan 1.3. Tried on a Steam Deck. On
  Ubuntu 24.04 only the installation, the menus and the films were tried, without a graphics card: reports are welcome.
- 17 GB of free space for an .iso. If your copy is a folder on the same drive, 4 GB: the files are not copied twice.

Good to know
- A new version: in the game PC SETTINGS, SYSTEM, CHECK FOR UPDATES. It is downloaded and checked on your yes. By hand: unpack
  the new download and start this setup, it finds the installed game and goes on with it. Also with the add-on that was made on
  a PC before. Saved games and settings stay.
- The game is in the folder TwistedMetal beside the download, or where you chose (installed before 1.0.4: in your home
  folder); saved games and settings in "player" there.
- Upscaling (PC SETTINGS, GRAPHICS): FSR 3 is built in. DLSS is downloaded from NVIDIA when you ask for it there; it was not
  tried on Linux with a GeForce card yet. FSR 4 and XeSS exist for Windows only.
- Repair: start the setup again and press REPAIR.
- To remove it: delete that folder, the entry in Steam, and .local/share/applications/twisted-metal.desktop.
- At each start the game asks this port's page on GitHub once whether there is a newer version. "Notify me of updates" in
  PC SETTINGS, SYSTEM, turns that off. Everything else only when you press a button that says so. It sends nothing about you.
- Never pass on the installed folder: it contains the game.

Without a window:  setup/setup.sh --install --folder FOLDER [--to FOLDER] [--download] [--update-no]     more: setup/setup.sh --help
Licences: licenses/READ-ME-FIRST.txt. A fan project: it has nothing to do with Sony or Valve and is not approved by them.
