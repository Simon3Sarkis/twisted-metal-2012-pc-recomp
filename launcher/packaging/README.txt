Twisted Metal - PC port, version 0.1.0
======================================

A native PC port of the PlayStation 3 game Twisted Metal (2012), made by static recompilation. The
game's own program is translated and compiled on your PC, once, from your own copy. It plays like the
PlayStation 3 version; by default the picture is sharper and smoother where your PC can do it.

You need your own copy of the game. No game files are included.

What you need
-------------
Recommended: the game (ISO or folder, no difference) together with update 1.06.
- Windows 10 or 11 (64 bit), a processor with AVX2 and FMA (Intel from 2013, AMD from 2015), 8 GB of memory, a
  graphics card with Vulkan 1.3. A processor with AVX-512 is used fully; it is asked while the game is prepared.
- Your copy of the disc, the edition for the USA (BCUS98106): a decrypted disc image (.iso) or a folder with
  PS3_GAME in it.
- Update 1.06. Installed in RPCS3 (dev_hdd0\game\BCUS98106; the easiest way: right click on the game in RPCS3, Check for
  Game Updates), or as its five packages (.pkg): 1.01, 1.02, 1.04, 1.05 and 1.06. All five are needed, one builds on the
  other. Your RPCS3 unpacks them during the installation, in a folder of the port's own; nothing in RPCS3 is changed.
- RPCS3 with the PlayStation 3 system software 4.92 installed. The game's program is encrypted. This port has
  no keys; it asks your own RPCS3 to decrypt it. Besides that and the packages of the update nothing of
  RPCS3 is used, and the game does not run in it.
  Without RPCS3: a folder with the decrypted files EBOOT.elf, libsre.prx, libspurs_jq.prx, tmxconfig.sdat.unedat.
- About 2 GB of free space, and 13 GB more if the disc is unpacked or copied. A copy in a folder can also be
  used where it is.

Starting it
-----------
- Run "Twisted Metal.exe". The first time a small setup window opens. Choose the folder with your game, or an ISO file, or
  drop it on the window (or on Twisted Metal.exe). The setup looks through the folder and the folders in it, and shows
  what it found of the three things above and what is missing. They may lie side by side in any order, and RPCS3 and the
  update it has installed are mostly found by themselves. "Change..." takes another one, "Look again" looks once more.
- It then decrypts, translates and compiles the game's program (from a minute on a fast PC to a quarter of an
  hour on a slow one), makes the shortcuts and starts the game. It can be stopped and goes on from there.
- From then on the game itself opens at once. There is no launcher: all settings are in the game's own menus.
- F1: the port's menu over the game, with the PC settings and QUIT TO DESKTOP. F2: frame rate and other numbers in a
  corner. F11 or Alt+Enter: whole screen or window. Alt+F4 or the window's X ends the game; in a match it asks first.
- The first start chooses settings that suit your display and graphics card: its resolution and shape, and as many
  pictures a second as PC and display can do (Frame rate: Unlocked, with vertical sync). The game keeps its speed
  with any number from 20 on. As on the console: Frame rate 30 FPS, Aspect ratio 16:9, Resolution 1280 x 720.
- An .iso next to the program is found by itself.
- The folder to install into must be writable and its name not longer than 125 letters; other alphabets are fine.
- After a new version of the port, or a new graphics driver, what has to be made again is made by itself. The game's
  window shows how far it is.
- Something damaged? The game says so and offers "Repair": it reads all files and makes only the bad ones again.
  If the game has to stop although its files are all right, it says that too, and why it stopped.
  You can start that yourself with "Twisted Metal.exe" --repair.
- The setup window once more: hold Shift while the game starts, choose it in the game's settings, or --setup.
- No administrator rights, no installer, no registry entries. To remove the port, delete its folder and the
  shortcuts. With an empty file portable.txt next to the program it installs right where it is.
- Without the window: "Twisted Metal.exe" --prepare --folder "D:\Games\Twisted Metal" looks through a folder in the same way;
  --game, --update and --decrypt name a single thing, --data where to put it.
- With RecompLauncher: it reads recomplauncher.json and asks for the same three things. The game then opens no
  windows of its own but the game's.

Files
-----
- Twisted Metal.exe is all you need to start. bin, tools and licenses belong to it.
- data: everything that is made on your PC. data\user holds your saved games, settings.ini (the settings, with an
  explanation behind each) and setup.ini (what the setup remembers): that is the folder to keep.
- bin\gamecontrollerdb.txt: buttons of controllers that are not known by themselves. A newer one may be put in its place.
- data\logs\setup.txt, data\build\run\log.txt: what happened, for reports. log_before.txt beside it: the same of a start
  that ended badly, kept until the next one does. If a file log.txt.spu.bin lies there too, please keep it for
  yourself: it has parts of the game in it.
- game, exe, generated, build and tmx_code.dll in data are made from your copy. Please never pass them on: they
  contain the game.

This port has no online services, sends nothing and never connects to the internet.
