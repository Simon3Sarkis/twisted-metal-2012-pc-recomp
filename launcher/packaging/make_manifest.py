"""Writes recomplauncher.json: python launcher/packaging/make_manifest.py OPTIONS.json [OUT.json]    (OPTIONS.json: "Twisted Metal.exe" --list-options OPTIONS.json)
The settings come from the port's own table, so RecompLauncher and the menus in the game always show the same rows. Checked by tests/check_manifest.py."""
import json, sys
from pathlib import Path
rows = json.loads(Path(sys.argv[1]).read_text('utf-8')); here = Path(__file__).parent; settings = []
for r in rows:
    key = f"{r['part']}/{r['name']}"
    if r['is_key']: continue
    settings.append({'id': r['key'], 'label': r['label'], 'help': r['help'], 'group': r['page'], 'choices': [{'label': v['label'], 'set': {key: v['value']}} for v in r['values']], 'defaults': {key: r['otherwise']}})
names = {'Return': 'Enter', 'Escape': 'Escape', 'Space': 'Space', 'LMB': 'Mouse1', 'RMB': 'Mouse2', 'MMB': 'Mouse3'}
settings.append({'id': 'keys', 'label': 'Keys', 'help': 'Keyboard and mouse. The buttons are those of the PlayStation controller.', 'group': 'Controls',
                 'bindings': {'separator': ', ', 'max': 2, 'actions': [{'label': r['label'], 'key': f"{r['part']}/{r['name']}"} for r in rows if r['is_key']], 'names': names}, 'defaults': {f"{r['part']}/{r['name']}": r['otherwise'] for r in rows if r['is_key']}})
groups = list(dict.fromkeys(s['group'] for s in settings))
m = {'$schema': 'https://recomplauncher.com/schema/recomplauncher.json', 'format': 1, 'name': 'Twisted Metal (PC port)',
     'inputs': [
         {'id': 'game', 'role': 'game', 'label': 'Your own Twisted Metal (2012) disc for PlayStation 3, USA edition BCUS98106', 'help': 'A decrypted disc image (.iso), or the folder that holds PS3_GAME. A folder is used where it is.', 'formats': [{'type': 'folder'}, {'type': 'file', 'extensions': ['iso']}]},
         {'id': 'update', 'role': 'update', 'label': 'Update 1.06', 'help': "RPCS3's folder, the folder BCUS98106 in its dev_hdd0/game, or a folder with the update's five packages (.pkg, 1.01 to 1.06).", 'formats': [{'type': 'folder'}]},
         {'id': 'decrypt', 'role': 'other', 'label': 'Your RPCS3 (rpcs3.exe), to decrypt the game', 'help': 'With the PS3 system software 4.92 installed in it. Or a folder with the decrypted files (see README.txt).', 'formats': [{'type': 'file', 'extensions': ['exe']}, {'type': 'folder'}]}],
     'prepare': {'program': ['Twisted Metal.exe'], 'args': ['--prepare', '--game', '{input:game}', '--update', '{input:update}', '--decrypt', '{input:decrypt}', '--data', '{data}'], 'label': "The game's program, translated and compiled from your copy", 'done': ['{data}/tmx_code.dll']},
     'start': {'program': ['Twisted Metal.exe'], 'args': ['--play', '--data', '{data}']},
     'config': [{'id': 'main', 'format': 'ini', 'file': [{'path': '{data}/user/settings.ini'}]}],
     'saves': ['{data}/user'],
     'folders': {'saves': [{'path': '{data}/user'}], 'logs': [{'path': '{data}/logs'}], 'build': [{'path': '{data}/build'}]},
     'actions': [{'id': 'saves', 'label': 'Saves', 'help': 'Your saved games and settings.', 'open': 'saves'}, {'id': 'shaders', 'label': 'Shader cache', 'help': "Shaders made for your graphics card. Clearing only helps if graphics look wrong after an update.", 'clear': 'build/run/shaders'}],
     'exit_codes': {'0': 'ok', '2': 'The game has to be prepared again: files are missing or damaged.', '3': "This PC cannot run the port: the processor is too old, or files of the port are missing."},
     'system': {'windows': {'version': '10'}}, 'groups': [{'id': g} for g in groups], 'settings': settings}
(Path(sys.argv[2]) if len(sys.argv) > 2 else here / 'recomplauncher.json').write_text(json.dumps(m, indent=2, ensure_ascii=False) + '\n', 'utf-8', newline='\n'); print(len(settings), 'settings')
