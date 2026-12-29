"""Makes the release: a folder and a zip a player only has to unpack.

  python tools/make_package.py ENGINE_CLONE OUT_FOLDER [--no-zip]

ENGINE_CLONE is a git clone of ps2-native-recomp that holds the commit named in framework.txt; it is only read. The engine goes in whole
(it is GPL-3.0: its source belongs to every copy), with the changes from patches/. Nothing of the game may be in the result:
tools/check_package.py looks for that and has the last word.
"""
import io, os, pathlib, shutil, subprocess, sys, tarfile, zipfile

HERE = pathlib.Path(__file__).resolve().parent.parent
clone, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]).resolve()
version = (HERE / 'VERSION').read_text().strip()
commit = dict(l.split(' ', 1) for l in (HERE / 'framework.txt').read_text().splitlines() if ' ' in l)['commit']
top = out / ('TreasurePlanetPS2-%s-windows-x64' % version)
if top.exists():
    sys.exit('%s is there already: take it away first' % top)


def licenses(here):
    """The notices of what is built into the start program or lies beside it."""
    ui = here / 'recomp-ui'
    return {'recomp-ui.txt': ui / 'LICENSE', 'imgui.txt': ui / 'src/third_party/imgui/LICENSE.txt', 'fonts.md': ui / 'assets/common/fonts/NOTICE.md',
            'pictures.md': ui / 'assets/common/img/NOTICE.md', 'ps2-pictures.txt': ui / 'assets/consoles/ps2/NOTICE.txt'}


engine = top / 'engine'
engine.mkdir(parents=True)
tar = subprocess.run(['git', '-C', str(clone), '-c', 'core.autocrlf=false', 'archive', commit], capture_output=True, check=True).stdout
with tarfile.open(fileobj=io.BytesIO(tar)) as t:
    t.extractall(engine, filter='data')
outside = dict(os.environ, GIT_CEILING_DIRECTORIES=str(engine.parent))     # git must not take the folder for a part of another project
for patch in sorted((HERE / 'patches').glob('*.patch')):
    subprocess.run(['git', '-c', 'core.autocrlf=false', 'apply', '--whitespace=nowarn', str(patch)], cwd=engine, env=outside, check=True)
    print('changed with', patch.name)
shutil.copy(HERE / 'assets/icon.ico', engine / 'assets/icon.ico')                 # until the setup has drawn the game's own (src/save_icon.cpp)
(engine / 'OUR_CHANGES.txt').write_text('ps2-native-recomp at commit %s, changed for Treasure Planet PS2 Recompiled with the patches in the folder source/patches.\n' % commit, newline='\n')

shutil.copy(HERE / 'build/TreasurePlanetPS2.exe', top)
for name in ('README.md', 'LICENSE', 'NOTICE.txt', 'recomplauncher.json', 'VERSION'):
    if (HERE / name).exists():
        shutil.copy(HERE / name, top)
for name in ('game', 'docs'):
    shutil.copytree(HERE / name, top / name)
for name in ('src', 'patches', 'tools'):                                    # everything the start program and the changes are made from
    shutil.copytree(HERE / name, top / 'source' / name, ignore=shutil.ignore_patterns('__pycache__'))
for name in ('CMakeLists.txt', 'build.sh', 'framework.txt', 'VERSION', 'assets/icon.ico'):
    (top / 'source' / name).parent.mkdir(parents=True, exist_ok=True)
    shutil.copy(HERE / name, top / 'source' / name)
shutil.copytree(HERE / 'build/assets', top / 'assets')                      # the start window's fonts and pictures
(top / 'licenses').mkdir()
for name, source in licenses(HERE).items():
    shutil.copy(source, top / 'licenses' / name)

files = sorted(p for p in top.rglob('*') if p.is_file())
print('%s: %d files, %.1f MB' % (top.name, len(files), sum(p.stat().st_size for p in files) / 1e6))
if '--no-zip' not in sys.argv:
    with zipfile.ZipFile(out / (top.name + '.zip'), 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for p in files:
            z.write(p, p.relative_to(out).as_posix())
    print('%s.zip: %.1f MB' % (top.name, (out / (top.name + '.zip')).stat().st_size / 1e6))
