# Turns the music and beeps of Arduwars FX into FX data.
# usage: python3 tools/tunes.py AWSOUNDS_CPP TUNES_TXT FXDATA_DIR
#   python3 tools/tunes.py --test     runs its own check
# TUNES_TXT (Assets/Music/tunes.txt) holds the tunes as `const uint8_t name[] PROGMEM = { N(pitch, length), ..., 0 };`.
# N(pitch, length)*n repeats a note n times.
# The pitch and length names and their order come from the two enums in AWSOUNDS_CPP, so the player and
# this tool can not disagree. One note is one byte: pitch * 8 + length. A 0 ends a tune.
# Writes FXDATA_DIR/tunes.txt: `tunes` (one 0 byte, so place 0 means silent), then every tune under its name,
# the beeps (names that start with "sound") first: the player keeps their places in one byte each.
# `THEME name tune bass tempo` lines (tune - for none) make `themes`: per theme the places of its tune and bass
# (16 bits, high byte first) and its tempo, in file order (the order of the Theme names in AWSounds.h).
# The `MISSIONS name ...` line makes `missionThemes`: the theme number of each story mission's scenes.
import os, re, sys

def names(cpp):
    cpp = re.sub(r'//[^\n]*', '', cpp)
    enums = [re.findall(r'\w+', body) for body in re.findall(r'enum\s*:\s*uint8_t\s*\{([^}]*)\}', cpp)]
    pitch = next(e for e in enums if e[:2] == ['R', 'e3'])
    length = next(e for e in enums if e[0] == 'L16')
    values = {n: i for i, n in enumerate(pitch)}
    for alias, of in re.findall(r'constexpr\s+uint8_t\s+(\w+)\s*=\s*(\w+)\s*;', cpp):
        if of in values: values[alias] = values[of]   # SD = a5
    return values, {n: i for i, n in enumerate(length)}

def tunes(text, pitch, length):
    text = re.sub(r'//[^\n]*', '', text)
    out = []
    for name, body in re.findall(r'const\s+uint8_t\s+(\w+)\s*\[\]\s*PROGMEM\s*=\s*\{(.*?)\}\s*;', text, re.S):
        notes = []
        for p, l, times, zero in re.findall(r'N\(\s*(\w+)\s*,\s*(\w+)\s*\)(?:\s*\*\s*(\d+))?|\b(0)\b', body):
            notes += [0] if zero else [pitch[p] << 3 | length[l]] * int(times or 1)   # N(R,L1)*200: 200 times
        if not notes or notes[-1] != 0 or 0 in notes[:-1]: sys.exit(f'{name}: a tune ends with one 0 and has none before')
        out.append((name, notes))
    return sorted(out, key=lambda t: not t[0].startswith('sound'))   # the beeps first, the rest in file order

def themes(text, tuneList):
    text = re.sub(r'//[^\n]*', '', text)
    at, place = {}, 1   # place 0 is the silent `tunes` byte
    for name, notes in tuneList:
        at[name] = place
        place += len(notes)
    at['-'] = 0
    rows = re.findall(r'^THEME\s+(\w+)\s+(\S+)\s+(\w+)\s+(\d+)\s*$', text, re.M)
    number = {r[0]: i for i, r in enumerate(rows)}
    data = []
    for name, tune, bass, tempo in rows:
        if tune not in at or bass not in at: sys.exit(f'THEME {name}: unknown tune')
        if not 8 < int(tempo) < 256: sys.exit(f'THEME {name}: tempo 9 to 255')
        data += [at[tune] >> 8, at[tune] & 255, at[bass] >> 8, at[bass] & 255, int(tempo)]
    missions = re.findall(r'^MISSIONS\s+(.*)$', text, re.M)
    if len(missions) != 1 or any(m not in number for m in missions[0].split()): sys.exit('one MISSIONS line of THEME names')
    return data, [number[m] for m in missions[0].split()]

def main(cpp, src, fxDir):
    pitch, length = names(open(cpp).read())
    tuneList = tunes(open(src).read(), pitch, length)
    themeData, missionThemes = themes(open(src).read(), tuneList)
    txt = ['// Made by tools/tunes.py from Assets/Music/tunes.txt. Do not edit.',
           '// One byte per note: pitch * 8 + length, a 0 ends a tune (AWSounds.cpp). A voice counts its place from `tunes`.',
           'tunes = uint8_t 0']
    for name, notes in tuneList:
        txt.append(f'{name} = uint8_t ' + ', '.join(map(str, notes)))
    txt.append('themes = uint8_t ' + ', '.join(map(str, themeData)))
    txt.append('missionThemes = uint8_t ' + ', '.join(map(str, missionThemes)))
    open(os.path.join(fxDir, 'tunes.txt'), 'w').write('\n'.join(txt) + '\n')
    print(f'tunes: {len(tuneList)}, themes: {len(themeData) // 5}, {sum(t.count(",") + 1 for t in txt[3:]) + 1} bytes')

def test():
    pitch, length = names('enum : uint8_t {\n R, e3, f3, // x\n a5, SN };\nconstexpr uint8_t SD = a5;\nenum : uint8_t { L16, L8 };')
    assert pitch == {'R': 0, 'e3': 1, 'f3': 2, 'a5': 3, 'SN': 4, 'SD': 3} and length == {'L16': 0, 'L8': 1}
    t = tunes('const uint8_t a[] PROGMEM = { N(e3,L8), N(SD, L16)*2, 0 };  // c\nconst uint8_t soundB[] PROGMEM = { N(R,L8), 0 };', pitch, length)
    assert t == [('soundB', [1, 0]), ('a', [9, 24, 24, 0])], t
    d, m = themes('THEME x - a 91\nTHEME y soundB a 120  // c\nMISSIONS y x y', t)
    assert d == [0, 0, 0, 3, 91, 0, 1, 0, 3, 120] and m == [1, 0, 1], (d, m)
    print('ok')

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']: test()
    else: main(*sys.argv[1:4])
