"""python loops_setting.py PROJECT [--write]   (after pc/apply_e7c.py and pc2/apply.py)   [sound] loops = 0 in settings.ini turns the native functions of the sound engine off, without another build. Only where the program is not Windows' (there the setting would need a line in the menus)"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('runtime/src/settings.cpp', """    { "sound", "on", "TMX_SOUND", "1", "0: silent", 0, 0, 0 },\n""", """    { "sound", "on", "TMX_SOUND", "1", "0: silent", 0, 0, 0 },\n#ifndef _WIN32\n    { "sound", "loops", "TMX_SOUND_LOOPS", "1", "1: the sound engine's busiest parts run as code of this port, faster. 0: as translated from the game; slower, on the Steam Deck the sound then has short gaps. If the game should ever stop inside the sound, try 0", 0, 0, 0 },\n#endif\n"""),
 ('runtime/src/effects_sound.cpp', "namespace rt { void log(const char* format, ...); }\n", "namespace rt { void log(const char* format, ...); }\nnamespace rt { void sound_loops_start() { const char* e = getenv(\"TMX_SOUND_LOOPS\"); if (e && *e == '0') { spu_functions(SpuFunctions{}); log(\"the sound engine runs as translated: loops = 0\"); } } }\n"),
 ('runtime/src/effects_sound.cpp', "#include <cstring>\n", "#include <cstdlib>\n#include <cstring>\n"),
 ('runtime/src/main.cpp', "settings_load(); rate_start();", "settings_load(); sound_loops_start(); rate_start();"),
 ('runtime/src/main.cpp', "void settings_load();", "void settings_load(); void sound_loops_start();"),
]
text, bad = {}, 0
for f, a, b in E:
    raw = (P / f).read_bytes().decode('utf8') if f not in text else text[f]; nl = '\\r\\n'.encode().decode('unicode_escape') if '\\r\\n'.encode().decode('unicode_escape') in raw else chr(10); a, b = a.replace(chr(10), nl), b.replace(chr(10), nl)
    if raw.count(b) == 1: text[f] = raw; continue
    if raw.count(a) != 1: print('NOT FOUND ONCE', raw.count(a), f, a[:70]); bad += 1; continue
    text[f] = raw.replace(a, b)
if bad: sys.exit('nothing written')
todo = [f for f, t in text.items() if (P / f).read_bytes() != t.encode('utf8')]
if '--write' in sys.argv:
    for f in todo: (P / f).write_bytes(text[f].encode('utf8'))
print(len(todo), 'files', 'written' if '--write' in sys.argv else 'to write', *todo)
