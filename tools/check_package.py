"""The last word before a release: is anything of the game in it?

  python tools/check_package.py PACKAGE.zip ENGINE_CLONE DISC.iso [--quick]

1. Every file must be known: from the engine's public commit, or one of our own files here, with the same content.
2. No 64 bytes in a row of the game may stand in the package, at any place: the disc image is read whole (a minute), or only its program
   file with --quick. Places that say nothing (plain text, one byte again and again) don't count. Shorter ones are listed: number tables
   that every program has.
3. No name out of the game's program may stand in our own files: addresses do as well, and the names are not ours to spread.
Exit code 0 and "PACKAGE OK", or the list of what is wrong.
"""
import pathlib, re, struct, subprocess, sys, zipfile
import numpy as np

HERE = pathlib.Path(__file__).resolve().parent.parent
package, clone, disc = zipfile.ZipFile(sys.argv[1]), sys.argv[2], pathlib.Path(sys.argv[3])
quick = '--quick' in sys.argv
wrong = []
commit = dict(l.split(' ', 1) for l in (HERE / 'framework.txt').read_text().splitlines() if ' ' in l)['commit']
tree = subprocess.run(['git', '-C', clone, 'ls-tree', '-r', commit], capture_output=True, text=True, check=True).stdout
known = {l.split('\t')[1]: l.split()[2] for l in tree.splitlines()}
changed = {l[6:].strip() for p in (HERE / 'patches').glob('*.patch') for l in p.read_text(encoding='utf-8').splitlines() if l.startswith('+++ b/')}


def git_id(data):
    import hashlib
    return hashlib.sha1(b'blob %d\0' % len(data) + data).hexdigest()


contents = {}
for info in package.infolist():
    name = info.filename.split('/', 1)[1]
    data = contents[name] = package.read(info)
    if name.startswith('engine/'):
        inner = name[7:]
        if inner == 'OUR_CHANGES.txt' or inner in changed or inner == 'assets/icon.ico' and data == (HERE / inner).read_bytes():
            continue
        if inner not in known:
            wrong.append('not a file of the engine: ' + name)
        elif git_id(data) != known[inner] and git_id(data.replace(b'\r\n', b'\n')) != known[inner]:
            wrong.append('differs from the engine\'s: ' + name)
    else:
        ours = HERE / ('build/' + name if name == 'TreasurePlanetPS2.exe' else name.removeprefix('source/'))
        if name.startswith('licenses/'):
            found = any(f.read_bytes() == data for f in (HERE / 'recomp-ui').rglob('*') if f.is_file() and f.stat().st_size == len(data))
        elif name.startswith('assets/'):                       # as in recomp-ui's own checkout, not only as in our build folder
            found = any(f.read_bytes() == data for f in (HERE / 'recomp-ui/assets').rglob(pathlib.Path(name).name))
        else:
            found = ours.is_file() and ours.read_bytes() == data
        if not found:
            wrong.append('not the same as our own file: ' + name)
print('%d files, %d of the engine changed by us: %s' % (len(contents), len(changed), ', '.join(sorted(changed))))

# --- the game's bytes ------------------------------------------------------------------------------------------------------------
owner, rows, place = [], [], []
for n, (name, data) in enumerate(contents.items()):
    if len(data) < 16:
        continue
    b = np.frombuffer(data, np.uint8)
    w = np.lib.stride_tricks.sliding_window_view(b, 16)
    text = ((b >= 32) & (b < 127)) | (b == 9) | (b == 10) | (b == 13) | (b == 0)
    c = np.concatenate([[0], np.cumsum(text)])
    keep = (c[16:] - c[:-16]) < 16                               # plain text (with the zeros at its end) says nothing about the game
    same = np.concatenate([[0], np.cumsum(b[1:] == b[:-1])])
    keep &= (same[15:] - same[:len(same) - 15]) < 10             # long runs of one byte neither
    v = np.ascontiguousarray(w[keep])
    rows.append(v.view(np.uint64).reshape(-1, 2))
    owner.append(np.full(len(v), n, np.int32))
    place.append(np.flatnonzero(keep).astype(np.int32))
rows, owner, place = np.concatenate(rows), np.concatenate(owner), np.concatenate(place)
mix = lambda a: a[:, 0] * np.uint64(0x9E3779B97F4A7C15) ^ a[:, 1]
key = mix(rows)
order = np.argsort(key)
key, owner, place = key[order], owner[order], place[order]
small = np.zeros(1 << 27, bool)                                  # a quick first look: most of the disc's rows end here
small[(key >> np.uint64(37)).astype(np.int64)] = True
print('%.1f million rows of the package to look for' % (len(key) / 1e6))


def program():
    with disc.open('rb') as f:
        data = f.read(400 << 20)
    at = data.find(b'\x7fELF')
    return [data[at:at + 3669168]]


def whole():
    with disc.open('rb') as f:
        while part := f.read(64 << 20):
            yield part


def run(a, i, b, j):                                             # how many bytes around these two places are the same
    n = 0
    while n < 65536 and i + n < len(a) and j + n < len(b) and a[i + n] == b[j + n]:
        n += 1
    m = 0
    while m < 65536 and i - m > 0 and j - m > 0 and a[i - m - 1] == b[j - m - 1]:
        m += 1
    return m + n, i - m


TENS = struct.pack('<30d', *[0.0] * 7, *[10.0 ** i for i in range(23)])     # 1, 10, 100, ...: in the C library of every program, the game's too
def counts(s):                                                   # 7, 8, 9, 10, ... in bytes or pairs of bytes: a table of steps, nobody's work
    b = np.frombuffer(s, np.uint8).astype(int)
    return any(len(b) > 16 and np.mean((b[k:] - b[:-k]) % 256 == (b[k] - b[0]) % 256) > .8 for k in (1, 2, 4))


names, best, size = list(contents), {}, 0
for part in program() if quick else whole():
    part = part[:len(part) // 16 * 16]
    size += len(part)
    a = np.frombuffer(part, np.uint64).reshape(-1, 2)            # the game's data stands at even places: every 16 bytes one row
    k = mix(a)
    maybe = np.flatnonzero(small[(k >> np.uint64(37)).astype(np.int64)])
    at = np.searchsorted(key, k[maybe])
    at[at == len(key)] = 0
    hit = key[at] == k[maybe]
    seen = set()
    for i, j in zip(maybe[hit], at[hit]):
        if (j, len(seen) > 5000) in seen or len(seen) > 5000:
            continue
        seen.add((j, False))
        data = contents[names[owner[j]]]
        n, start = run(data, int(place[j]), part, int(i) * 16)
        if data[start:start + n].strip(b'\0') in TENS or counts(data[start:start + n]):
            continue
        if n >= 16 and n > best.get(owner[j], (0, 0))[0]:
            best[owner[j]] = (n, start)
print('%.0f MB of the disc compared' % (size / 1e6))
for n, (length, start) in sorted(best.items(), key=lambda h: -h[1][0]):
    print('  %4d bytes in a row as on the disc: %s at %X: %s' % (length, names[n], start, contents[names[n]][start:start + 24].hex()))
    if length >= 64:
        wrong.append('%d bytes in a row as on the disc in %s' % (length, names[n]))

# --- the game's names ------------------------------------------------------------------------------------------------------------
elf = program()[0]
table, = struct.unpack_from('<I', elf, 32)
many, = struct.unpack_from('<H', elf, 48)
sections = [struct.unpack_from('<10I', elf, table + 40 * i) for i in range(many)]
theirs = set()
for s in sections:
    if s[1] == 2:                                                # the list of names
        letters = sections[s[6]][4]
        for o in range(s[4], s[4] + s[5], 16):
            at = letters + struct.unpack_from('<I', elf, o)[0]
            name = elf[at:elf.index(b'\0', at)]
            theirs |= {name, re.split(rb'(?<=.)__(?=[0-9FQC])', name)[0], *re.findall(rb'(?<=[0-9])[A-Z][A-Z0-9_]{5,}', name)}
theirs = {n for n in theirs if len(n) >= 6 and (b'_' in n or re.search(rb'[a-z][A-Z]', n))}
word = re.compile(rb'[A-Za-z_][A-Za-z0-9_]{5,}')
usual = {w for name, data in contents.items() if name.startswith(('engine/', 'licenses/', 'assets/')) and name[7:] not in changed for w in word.findall(data)}
print('%d names of the game looked for in our own files' % len(theirs))
if len(theirs) < 5000:
    wrong.append("the game's list of names was not read right")
for name, data in contents.items():                               # not the program: its libraries use some of the same words; its source is checked
    if not name.startswith(('engine/', 'licenses/', 'assets/')) and not name.endswith('.exe') and (found := {w.decode() for w in word.findall(data) if w in theirs} - {w.decode() for w in usual}):
        wrong.append('names of the game in %s: %s' % (name, ', '.join(sorted(found)[:6])))
print('\n'.join(wrong) if wrong else 'PACKAGE OK')
sys.exit(bool(wrong))
