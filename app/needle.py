"""Makes needle.m4a and windows/res/needle.wav, the sound of a needle landing on a record: python3 needle.py. Nothing is recorded; every pop is worked out here."""
import math, os, random, struct, subprocess, tempfile, wave
HERE = os.path.dirname(os.path.abspath(__file__))
RATE, LONG, FADE = 48000, 3.0, 1.3        # the pops thin out from FADE on, under the start of the song
r = random.Random(33); n = int(RATE * LONG); out = [[0.0] * n for _ in range(2)]
def add(at, sound, pan=0.0):
    for c, g in enumerate((1 - max(0, pan), 1 + min(0, pan))):
        for i, v in enumerate(sound):
            if at + i < n: out[c][at + i] += v * g
def thump(loud, pitch, long):              # the tip meeting the vinyl, felt more than heard
    return [loud * math.sin(2 * math.pi * pitch * (1 - 0.25 * i / long) * i / RATE) * math.exp(-5 * i / long) * min(1, i / 60) for i in range(int(long))]
def pop(loud, pitch, long):
    p = r.random() * 6.28; return [loud * math.sin(2 * math.pi * pitch * i / RATE + p) * math.exp(-6 * i / long) * min(1, i / 4) for i in range(int(long))]
add(0, thump(0.30, 78, 0.16 * RATE)); add(int(0.004 * RATE), pop(0.16, 1900, 0.006 * RATE)); add(int(0.085 * RATE), thump(0.11, 92, 0.09 * RATE)); add(int(0.088 * RATE), pop(0.07, 2600, 0.004 * RATE))
t = 0.10
while t < LONG - 0.1:
    t += r.expovariate(26); loud = min(0.26, 0.022 * r.paretovariate(1.25)); add(int(t * RATE), pop(loud, r.uniform(1400, 5200), r.uniform(0.0008, 0.0035) * RATE), r.uniform(-0.6, 0.6))
low = [0.0, 0.0]; rumble = 0.0
for i in range(n):                         # the hush of the groove
    rumble += 0.004 * (r.gauss(0, 1) - rumble)
    for c in range(2): low[c] += 0.35 * (r.gauss(0, 1) - low[c]); out[c][i] += (0.0045 * low[c] + 0.05 * rumble) * min(1, i / (0.05 * RATE))
for c in out:
    for i in range(int(FADE * RATE), n): c[i] *= math.cos(math.pi / 2 * (i / RATE - FADE) / (LONG - FADE)) ** 2
with tempfile.TemporaryDirectory() as d:
    w = wave.open(d + "/n.wav", "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(RATE)
    w.writeframes(b"".join(struct.pack("<hh", *(int(max(-1, min(1, c[i])) * 32767) for c in out)) for i in range(n))); w.close()
    subprocess.run(["/usr/bin/afconvert", "-f", "m4af", "-d", "aac", "-b", "128000", d + "/n.wav", HERE + "/needle.m4a"], check=True)
    for c in out: c[:] = [v * 0.8 for v in c]       # Windows plays it as loud as it is; the Mac turns it down itself
    w = wave.open(d + "/w.wav", "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(RATE)
    w.writeframes(b"".join(struct.pack("<hh", *(int(max(-1, min(1, c[i])) * 32767) for c in out)) for i in range(n))); w.close()
    subprocess.run(["/usr/bin/afconvert", "-f", "WAVE", "-d", "LEI16@32000", d + "/w.wav", HERE + "/../windows/res/needle.wav"], check=True)
