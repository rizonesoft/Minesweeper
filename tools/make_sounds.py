"""Make the sounds of the game: src/sound_data.c.

    python3 tools/make_sounds.py [--check]

The four stand behind each other in one recording, with silence between. All is
computed with whole numbers, so every Python on every system writes the same bytes.
A note is (start ms, length ms, pitch at its start, pitch at its end): it rises for
4 ms, dies away to nothing, and its pitch moves in a straight line.
"""
import argparse
import os
import sys
import tempfile
from pathlib import Path

RATE = 24000
PEAK = 32767*10**4//39811  # -12 dB of full scale
LONGEST = 400
ATTACK = 4
SILENCE = 20
SOUNDS = [
    ("OPEN_SOUND", 60, 70, [(0, 60, 620, 480)]),
    ("FLAG_SOUND", 90, 70, [(0, 40, 880, 860), (50, 40, 1180, 1150)]),
    ("WIN_SOUND", 400, 100, [(0, 120, 523, 523), (125, 120, 659, 659), (250, 150, 784, 784)]),
    ("LOSS_SOUND", 350, 100, [(0, 350, 220, 110)]),
]
TARGET = Path(__file__).resolve().parents[1] / "src/sound_data.c"


def samples(ms):
    return ms*RATE//1000


def note(length, begin, end, loud):
    """One note. Its wave is two parabolas a turn, which is almost a sine and soft."""
    count, attack, turn = samples(length), samples(ATTACK), 0
    for i in range(count):
        at = turn//RATE % 65536
        half = at % 32768
        wave = 4*half*(32768 - half)*(1 if at < 32768 else -1)  # up to 2**30
        rise = min(i, attack)
        fall = count - 1 - i
        yield wave*rise*fall*fall*(PEAK*loud//100)//(attack*(count - 1)**2 << 30) if wave >= 0 else \
            -(-wave*rise*fall*fall*(PEAK*loud//100)//(attack*(count - 1)**2 << 30))
        turn += (begin*(count - 1 - i) + end*i)*65536//(count - 1)


def recording():
    """All samples, and for each sound its name, first sample and length."""
    data, table = [], []
    for name, length, loud, notes in SOUNDS:
        sound = [0]*samples(length)
        for start, long, begin, end in notes:
            for i, value in enumerate(note(long, begin, end, loud), samples(start)):
                sound[i] = value
        table.append((name, len(data), len(sound)))
        data += sound + [0]*samples(SILENCE)
    return data, table


def faults(data, table):
    """What is wrong with a recording, each by the name of its sound."""
    for name, first, count in table:
        sound = data[first:first + count]
        if count > samples(LONGEST):
            yield f"{name} is longer than {LONGEST} ms"
        if max(map(abs, sound)) > PEAK:
            yield f"{name} is louder than {PEAK}"
        if max(map(abs, sound)) < PEAK//4:
            yield f"{name} is hardly heard"
        if sound[0] or sound[-1]:
            yield f"{name} does not begin and end at zero"


def source(data, table):
    lines = ["/* Made by tools/make_sounds.py. Change the sounds there. */", '#include "sounds.h"', "",
             "const SoundPlace sound_places[SOUND_COUNT] = {",
             *(f"    [{name}] = {{{first},{count}}}," for name, first, count in table), "};", "",
             "const int16_t sound_samples[] = {",
             *("    " + ",".join(map(str, data[i:i + 20])) + "," for i in range(0, len(data), 20)), "};",
             "const int sound_sample_count = sizeof sound_samples/sizeof *sound_samples;", ""]
    return "\n".join(lines).encode("ascii")


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="only say whether the file is what this makes")
    parser.add_argument("--out", type=Path, default=TARGET)
    options = parser.parse_args(arguments)
    data, table = recording()
    if wrong := list(faults(data, table)):
        print(*wrong, sep="\n", file=sys.stderr)
        return 1
    made = source(data, table)
    if options.check:
        if not options.out.is_file() or options.out.read_bytes().replace(b"\r\n", b"\n") != made:
            print(f"{options.out} is not what tools/make_sounds.py makes: run it", file=sys.stderr)
            return 1
        return 0
    handle, new = tempfile.mkstemp(dir=options.out.parent, prefix=".sounds-")
    try:
        with os.fdopen(handle, "wb") as file:
            file.write(made)
        os.chmod(new, 0o644)
        os.replace(new, options.out)
    except BaseException:
        Path(new).unlink(missing_ok=True)
        raise
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
