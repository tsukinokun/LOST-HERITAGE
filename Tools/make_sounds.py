"""音楽と効果音を作って Assets/Sound に書き出す。

    python -I Tools/make_sounds.py

素材は使わず、すべて計算で作る。標準ライブラリだけで動く（1〜2分かかる）。
音楽は同じ長さの4本で、ゲームが同時に鳴らし、世界の修復度に合わせて音量を変える。
"""
import array
import cmath
import math
import random
import wave
from pathlib import Path

RATE = 22050
OUT = Path(__file__).resolve().parent.parent / "Assets" / "Sound"
BARS = 8
BAR = 4.0                       # 1小節の秒数（1拍 = 1秒）
LOOP = int(BARS * BAR * RATE)

CHORDS = [
    (45, 52, 57, 60, 64), (41, 48, 57, 60, 64), (48, 55, 60, 64, 67), (43, 50, 59, 62, 67),
    (50, 57, 60, 65, 69), (45, 52, 57, 60, 64), (41, 48, 57, 60, 64), (43, 50, 60, 62, 67),
]
MELODY = [
    (0, 76), (1.5, 74), (2, 72), (4, 69), (6, 72), (8, 67), (9.5, 72), (10, 76), (12, 74), (14, 71),
    (16, 77), (17.5, 76), (18, 74), (20, 72), (22, 69), (24, 69), (25, 72), (26, 76), (28, 74), (29.5, 72), (30, 71),
]


def hz(note):
    return 440.0 * 2 ** ((note - 69) / 12)


def tone(buf, start, freq, seconds, amp, partials, attack=0.005, release=0.05, wrap=False):
    """減衰する倍音の和を足す。partials は (倍率, 大きさ, 減衰の速さ)。wrap なら末尾からはみ出た分を先頭へ回す。"""
    count, first, size = int(seconds * RATE), int(start * RATE), len(buf)
    rise, fall = max(1, int(attack * RATE)), max(1, int(release * RATE))
    for ratio, level, decay in partials:
        if freq * ratio > RATE * 0.45:
            continue
        z = complex(0, -amp * level)
        step = cmath.exp(complex(-decay / RATE, 2 * math.pi * freq * ratio / RATE))
        for i in range(count):
            at = first + i
            if at >= size:
                if not wrap:
                    break
                at %= size
            gain = min(1.0, i / rise, (count - i) / fall)
            buf[at] += z.real * gain
            z *= step


def noise(buf, start, seconds, amp, cutoff, decay, rng, high=0.0):
    """こもった雑音を足す。cutoff が 1 に近いほど明るい。"""
    low = slow = 0.0
    first, count = int(start * RATE), int(seconds * RATE)
    for i in range(min(count, len(buf) - first)):
        low += (rng.uniform(-1, 1) - low) * cutoff
        slow += (low - slow) * high
        buf[first + i] += (low - slow if high else low) * amp * math.exp(-decay * i / RATE) * min(1.0, i / 60, (count - i) / 200)


def save(name, buf, peak):
    top = max(max(buf), -min(buf), 1e-9)
    data = array.array("h", (int(v / top * peak * 32767) for v in buf))
    with wave.open(str(OUT / (name + ".wav")), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(data.tobytes())
    print(name, f"{len(data) / RATE:.1f}s")


PIANO = [(1, 1, 1.1), (2.001, 0.45, 1.7), (3.003, 0.22, 2.4), (4.007, 0.1, 3.4), (5.012, 0.05, 4.5)]
BELL = [(1, 1, 2.2), (2.76, 0.35, 4.0), (5.4, 0.12, 7.0)]


def music():
    # 風。長めに作り、はみ出した分を先頭に重ねて継ぎ目を消す
    rng, fade = random.Random(3), int(2 * RATE)
    raw, low, lower = [], 0.0, 0.0
    for i in range(LOOP + fade):
        low += (rng.uniform(-1, 1) - low) * 0.05
        lower += (low - lower) * 0.01
        t = i / LOOP * 2 * math.pi
        raw.append((low - lower) * (0.6 + 0.25 * math.sin(3 * t) + 0.15 * math.sin(7 * t + 1)))
    for i in range(fade):
        k = i / fade
        raw[i] = raw[i] * math.sqrt(k) + raw[LOOP + i] * math.sqrt(1 - k)
    save("MusicWind", raw[:LOOP], 0.5)

    piano = [0.0] * LOOP
    for bar, chord in enumerate(CHORDS):
        tone(piano, bar * BAR, hz(chord[0]), 5, 0.5, PIANO, wrap=True, release=0.4)
        tone(piano, bar * BAR + 1, hz(chord[1]), 4, 0.28, PIANO, wrap=True, release=0.4)
        tone(piano, bar * BAR + 2, hz(chord[2]), 4, 0.25, PIANO, wrap=True, release=0.4)
    for beat, note in MELODY:
        tone(piano, beat, hz(note), 4, 0.5, PIANO, wrap=True, release=0.4)
    save("MusicPiano", piano, 0.8)

    strings = [0.0] * LOOP
    for bar, chord in enumerate(CHORDS):
        for note in chord[1:]:
            for detune in (0.997, 1.003):
                tone(strings, bar * BAR, hz(note) * detune, BAR + 1.5, 0.2, [(k, 1 / k ** 1.8, 0) for k in range(1, 6)], attack=1.4, release=1.5, wrap=True)
    save("MusicStrings", strings, 0.7)

    bells = [0.0] * LOOP
    for bar, chord in enumerate(CHORDS):
        for i, pick in enumerate((2, 3, 4, 3, 2, 4, 3, 4)):
            tone(bells, bar * BAR + i * 0.5, hz(chord[pick] + 12), 2.0, 0.3 if i % 4 else 0.45, BELL, wrap=True, release=0.3)
    save("MusicBells", bells, 0.6)


def effects():
    rng = random.Random(7)

    def new(seconds):
        return [0.0] * int(seconds * RATE)

    b = new(0.6)
    for i in range(6):
        noise(b, i * 0.075, 0.06, 1 - i * 0.1, 0.5, 70, rng)
        tone(b, i * 0.075, 900 + 130 * (i % 3), 0.05, 0.3, [(1, 1, 60)])
    save("Dice", b, 0.6)

    b = new(0.18)
    tone(b, 0, 620, 0.16, 1, [(1, 1, 30), (2.7, 0.3, 60)])
    save("Step", b, 0.35)

    b = new(0.9)
    tone(b, 0, hz(79), 0.5, 0.7, BELL)
    tone(b, 0.1, hz(84), 0.8, 0.9, BELL)
    save("Gain", b, 0.5)

    b = new(0.9)
    tone(b, 0, hz(57), 0.5, 0.8, PIANO)
    tone(b, 0.16, hz(53), 0.7, 0.9, PIANO, release=0.3)
    save("Loss", b, 0.6)

    b = new(3.0)
    for i, note in enumerate((69, 72, 76, 81, 84, 88)):
        tone(b, i * 0.11, hz(note), 2.4, 0.6, BELL, release=0.6)
        tone(b, i * 0.11, hz(note - 12), 2.4, 0.3, PIANO, release=0.6)
    save("Torch", b, 0.7)

    b = new(1.8)
    for at in (0, 0.14):
        noise(b, at, 0.12, 1.2, 0.25, 40, rng)
        tone(b, at, 190, 0.15, 0.8, [(1, 1, 30), (2.3, 0.4, 45)])
    for note in (72, 79, 84):
        tone(b, 0.32, hz(note), 1.4, 0.5, BELL, release=0.4)
    save("Restore", b, 0.6)

    b = new(2.2)
    for freq in (58, 61.5, 87):
        tone(b, 0, freq, 2.1, 0.6, [(1, 1, 0.6), (2, 0.4, 0.8), (3, 0.2, 1)], attack=0.7, release=0.9)
    noise(b, 0.2, 1.6, 1.0, 0.04, 0.8, rng)
    save("Shadow", b, 0.7)

    b = new(0.4)
    noise(b, 0, 0.3, 1.0, 0.6, 9, rng, high=0.15)
    tone(b, 0.12, hz(88), 0.25, 0.25, BELL)
    save("Card", b, 0.4)

    b = new(2.6)
    tone(b, 0, 130, 2.5, 1, [(1, 1, 1.4), (1.51, 0.6, 1.8), (2.02, 0.4, 2.2), (2.93, 0.25, 3), (4.1, 0.15, 4)], attack=0.01, release=0.6)
    save("Event", b, 0.6)

    b = new(2.8)
    for at, notes in ((0, (60, 64, 67)), (0.28, (62, 67, 71)), (0.56, (64, 67, 72, 76))):
        for note in notes:
            tone(b, at, hz(note), 2.2, 0.5, PIANO, release=0.6)
            tone(b, at, hz(note + 12), 1.8, 0.2, BELL, release=0.6)
    save("Result", b, 0.7)

    b = new(0.2)
    tone(b, 0, 880, 0.15, 1, [(1, 1, 35), (2, 0.3, 50)])
    save("Select", b, 0.3)

    # 季節の恵み：鈴が転がるように昇り、最後に明るい和音が残る（ほかの音の乱数を変えないよう、最後に作る）
    b = new(3.4)
    for i, note in enumerate((72, 74, 76, 79, 81, 84, 86, 88, 91)):
        tone(b, i * 0.07, hz(note), 1.2, 0.35 + 0.03 * i, BELL, release=0.5)
    for i in range(10):
        noise(b, 0.05 + i * 0.06, 0.05, 0.25, 0.7, 60, rng, high=0.5)
    for note in (76, 79, 84, 88):
        tone(b, 0.75, hz(note), 2.4, 0.4, BELL, release=0.9)
        tone(b, 0.75, hz(note - 24), 2.4, 0.25, PIANO, release=0.9)
    save("Blessing", b, 0.6)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    effects()
    music()
