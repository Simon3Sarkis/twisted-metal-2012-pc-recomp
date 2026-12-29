"""Twisted Metal (2012) for the general Linux setup (kit: linux_setup). Everything that is this game and no other: what the player's files have to look like, and the steps from them to the game's own code."""
from pathlib import Path
import ps3
from words import _
TITLE, PROGRAM, FOLDER, TITLE_ID, VERSION = 'Twisted Metal', 'twisted-metal', 'TwistedMetal', 'BCUS98106', '1.0.4'
PAGE = 'Simon3Sarkis/twisted-metal-2012-pc-recomp'                        # the public page with the releases: "Check for updates" looks there
CODE = 'tmx_code.so'                                                   # the player's half: the game's own program, translated and compiled here
EDITION = 'Twisted Metal, US edition (BCUS98106)'; SOUNDS_LIKE = ('twistedmetal',)
SAMPLE = (('PS3_GAME/USRDIR/EBOOT.BIN', 16309120), ('PS3_GAME/USRDIR/audio/globals/weapons.bnk', 9869579), ('PS3_GAME/USRDIR/audio/globals/global.bnk', 3053440), ('PS3_GAME/USRDIR/tmxconfig.sdat', 22080), ('PS3_GAME/TROPDIR/NPWR00295_00/TROPHY.TRP', 4793392))      # always there; the first one is the program and begins with SCE if the copy is decrypted
DISC_FILES, DISC_BYTES = 10506, 13_150_000_000                                                     # of a whole copy
DISC_NAMES = ps3.names_of((Path(__file__).resolve().parent / 'disc_names.txt').read_text('utf8'))      # all of its files with their lengths: a copy whose names another program has cut is put right
SYSTEMS, SYSTEMS_TEXT = ('4.92', '4.93'), '4.92 / 4.93'
UPDATE = '1.06'; UPDATE_SAMPLE = (('USRDIR/globals/globals.psarc', 18315335), ('USRDIR/EBOOT.BIN', 16375792))
PACKAGES = (('01.01', 87218192, '3b234dfe45e774b3e2d4efcdb979d0b63845b7fd'), ('01.02', 16464752, 'acd459b4269e97776ffd49bc0a3141f56929c1b0'), ('01.04', 24379904, '95164902847b04f47e75bd49042196e01eac7519'), ('01.05', 17679360, 'bdc9d10e862c2aa1ea957ef745e2face8e9fac50'), ('01.06', 19434944, 'b6e1c09d8d707bb8aaeca9dd160aad3739621d93'))      # Sony's public list for this game: version, length, SHA-1
_SONY = 'http://b0.ww.np.dl.playstation.net/tppkg/np/BCUS98106/BCUS98106_T16/ebd8fef698a5b1e4/UP9000-BCUS98106_00-TWISTEDMETAL'
PARCELS = dict(
    rpcs3=[dict(what='RPCS3', source='github.com/RPCS3', url='https://github.com/RPCS3/rpcs3-binaries-linux/releases/download/build-127867be7ace3eb40b2bdc0ac0b2e75bfedce18b/rpcs3-v0.0.44-20783-127867be_linux64.AppImage', file='rpcs3-v0.0.44-20783-127867be_linux64.AppImage', bytes=84066152, sha256='4f06dfa1f02b917ae09d19a48ac579365557a4ceb43eb1918f6bb71f6b9d8f89')],
    system=[dict(what='PS3 system software 4.93', source='playstation.net', url='http://dus01.ps3.update.playstation.net/update/ps3/image/us/2026_0318_a2b60b6ac1d2e49e230144345616927c/PS3UPDAT.PUP', file='PS3UPDAT.PUP', bytes=206197916, sha256='158471fd834f8ea8036136b6aab43cd86c7ba73d79ca30e0af3c0fe0001cf365')],
    update=[dict(what=f'Update {v}', source='playstation.net', url=f'{_SONY}{n}-PE.pkg', file=f'update_{n[:4]}.pkg', bytes=b, sha256=s) for v, n, b, s in (
        ('1.01', '0101-A0101-V0101', 87218192, 'e3bc478721dba9e1735ad1ca6263d003ec1dd3867400842212aca21c2fb6b354'), ('1.02', '0102-A0102-V0100', 16464752, '2a38d431d7999c18f41c3d3e59494f667f20abf89a7750a34b5589455f05457e'), ('1.04', '0104-A0104-V0100', 24379904, '34d78443491f0c5b9bbbd4eb2c8f1c542ee9be025f702eca76df29b3db1b7148'),
        ('1.05', '0105-A0105-V0100', 17679360, '03f183c07ce25934a06e9b0456fb0444a9e25f74efb3e45d0887fdee1d5fe599'), ('1.06', '0106-A0106-V0101', 19434944, '4b731bbfe715f09816a79ce3cd75a1778ebd02c8589bcc2e5a4097d82c050464'))])
def WHAT_TO_BRING(): return _('It is the edition for the USA, BCUS98106: a decrypted disc image (.iso), or a folder with PS3_GAME in it.')
def UPDATE_HELP(): return _('The game works without it, as it came on the disc. With update 1.06 it is better tested: recommended.')
# ---- decrypted programs: from, the name for RPCS3, the name it gives, where to, SHA-1 of the right one, kind
def number(version): return 'v' + version.replace('.', '')
EBOOT = {'1.06': 'cab01190660ca4548e071bfb01e5a658bfd1bd54', '1.00': '3f79f08dd5e8e4c12f799f83194a3cb59f386c90'}; CHANGES = {'1.06': 'patches.txt', '1.00': 'patches_100.txt'}
def version_of(update): return '1.06' if update else '1.00'
def encrypted(version):
    return [(('update', 'USRDIR/EBOOT.BIN') if version != '1.00' else ('disc', 'PS3_GAME/USRDIR/EBOOT.BIN'), 'EBOOT.BIN', 'EBOOT.elf', f'exe/{number(version)}/EBOOT.elf', EBOOT[version], 'program'),
            (('disc', 'PS3_GAME/USRDIR/tmxconfig.sdat'), 'tmxconfig.sdat', 'tmxconfig.sdat.unedat', 'exe/sdat/disc/tmxconfig.sdat.unedat', 'a43574de23fa2ef5fa966f271efb5c3eeb0b9355', 'program'),
            (('system', 'sys/external/libsre.sprx'), 'libsre.sprx', 'libsre.prx', 'exe/fw492/libsre.prx', 'c2f5d2dbf1c58eadcc3367dc34b28f80c4251a67', 'library'),
            (('system', 'sys/external/libspurs_jq.sprx'), 'libspurs_jq.sprx', 'libspurs_jq.prx', 'exe/fw492/libspurs_jq.prx', '4a0ac9ab98ce95595f5314f6ed0b426295c97698', 'library')]
# ---- translating: rounds of commands; those of one round may run at the same time. {t}: the tools (copied to where exe lies, the scripts look for it beside them), {ppu}, {py}. All paths from the working folder
def rounds(version):
    v = number(version); py = ['{py}', '-I', '-B', '-X', 'utf8']
    return [[[*py, 'tools/ppu/link_prx.py', 'exe/fw492/libsre.prx', '0x02000000', 'exe/fw492/libsre.elf'], [*py, 'tools/ppu/link_prx.py', 'exe/fw492/libspurs_jq.prx', '0x02040000', 'exe/fw492/libspurs_jq.elf']],
            [[*py, 'tools/scan/spu_library.py', 'exe/fw492/spu'], [*py, 'tools/scan/spu_programs.py', f'exe/{v}/EBOOT.elf', f'exe/{v}/spu']],
            [['{ppu}', f'exe/{v}/EBOOT.elf', 'generated/ppu', '--patches', f'tools/ppu/{CHANGES[version]}'], ['{ppu}', '--module', 'libsre', '1000', 'exe/fw492/libsre.elf', 'generated/libsre'], ['{ppu}', '--module', 'libspurs_jq', '1100', 'exe/fw492/libspurs_jq.elf', 'generated/libspurs_jq'], [*py, 'tools/spu/translate.py', f'exe/{v}/spu', 'exe/fw492/spu', 'generated/spu']]]
# ---- compiling, exactly as the Steam Deck version 1.0.0 has it (code_for_deck.py): the same code comes out as on Windows. Never -ffreestanding: then every memcpy of 4 or 8 bytes in the translated code becomes a call
FLAGS = '--target=x86_64-unknown-linux-gnu -std=c++20 -O2 -fPIC -fvisibility=hidden -nostdinc -fms-extensions -fno-strict-aliasing -Xclang -fms-volatile -ffp-contract=off -march=haswell -mtune=znver2 -fno-math-errno -fno-omit-frame-pointer -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -w -DTMX_MODULE'.split()
GROUPS = (('ppu', 'generated/ppu/*.cpp', []), ('libsre', 'generated/libsre/*.cpp', ['-frounding-math']), ('libspurs_jq', 'generated/libspurs_jq/*.cpp', ['-frounding-math']), ('spu', 'generated/spu/*.cpp', ['-DTMX_SPU_ONLY_NARROW', '-frounding-math']), ('split', 'code/module.cpp', ['-frounding-math']))
INCLUDES = ('code/linux', '{clang}', 'include', 'code')                # in this order; {clang}: the compiler's own
LINK = '-shared -Bsymbolic --gc-sections --no-undefined -z now -z relro --build-id=sha1 -soname tmx_code.so --strip-all'.split()
def PROFILE(version): return 'profile.profdata' if version == '1.06' else None      # how often which piece of code runs, for a faster result
LEAST_FILES, LEAST_BYTES, MARK = 600, 20_000_000, b'tmx_game_code\0'
KEEP = ('exe',)                                                        # of the working folder, into data/ of the installation
SAVE = dict(name='BCUS98106-FIXED-', trophies='NPWR00295_00')
# ---- how long the parts take on a Steam Deck, in seconds: for the bar and the time left
SECONDS = dict(rpcs3=8, update=20, decrypt=3, translate=42, compile=752, disc=60, finish=5, shaders=15)
WORK_ROOM = 2_600_000_000                                              # bytes that the work needs beside the game's files
