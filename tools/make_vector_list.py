"""Makes game/vector_programs.txt: where the game's vector programs stand in its own program file (SCUS_971.46).

  python tools/make_vector_list.py GAME_FOLDER SCUS_971.46

GAME_FOLDER is a games/<name> folder of the engine that was played: the runner keeps every vector program it meets in its vu0 and vu1
folders. The list holds positions only, nothing of the game. The setup puts the same files together from the player's own disc, so the
game is compiled with all of them and nobody has to play it slowly first. Every file is rebuilt here from the list and compared.
"""
import pathlib, sys

HERE = pathlib.Path(__file__).resolve().parent.parent
folder, program = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]).read_bytes()


def pieces_of(image):
    """[(place in the image, place in the program, length)], the longest piece each time; zeros between them are left out."""
    out, i, n = [], 0, len(image)
    while i < n:
        if image[i:i + 8] == bytes(8):
            i += 8
            continue
        key, best, at = image[i:i + 32], None, -1
        while (at := program.find(key, at + 1)) >= 0:
            length = len(key)
            while i + length < n and image[i + length:i + length + 8] == program[at + length:at + length + 8]:
                length += 8
            if best is None or length > best[1]:
                best = (at, length)
        if best is None:
            sys.exit('not in the program: %#x' % i)
        out.append((i, *best))
        i += best[1]
    return out


images, files = {}, []
for kind in ('vu0', 'vu1'):
    for path in sorted((folder / kind).glob('*.bin')):
        data = path.read_bytes()
        if data not in images:
            images[data] = (len(images) + 1, pieces_of(data))
        files.append((kind, path.name, data))

lines = ['# Where the vector programs stand in SCUS_971.46 (made by tools/make_vector_list.py; positions only).',
         '# image NUMBER SIZE, then its pieces: place in the image, place in the program, length (hexadecimal).',
         '# file FOLDER NAME IMAGE: a program the runner asks for, by its own name.']
for data, (number, pieces) in images.items():
    lines.append('image %d %X' % (number, len(data)))
    lines += ['%X %X %X' % p for p in pieces]
lines += ['file %s %s %d' % (kind, name, images[data][0]) for kind, name, data in files]
(HERE / 'game/vector_programs.txt').write_text('\n'.join(lines) + '\n', newline='\n')

for kind, name, data in files:                       # the proof: the same bytes again, from the list alone
    again = bytearray(len(data))
    for place, at, length in images[data][1]:
        again[place:place + length] = program[at:at + length]
    if bytes(again) != data:
        sys.exit('%s does not come out the same' % name)
print('%d programs from %d images, all the same again; the list has %d bytes' % (len(files), len(images), (HERE / 'game/vector_programs.txt').stat().st_size))
