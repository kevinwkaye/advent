#!/usr/bin/env python3
"""Day 22: writes, plays and mixes the 'Inside Job' EP.

Every part is written here as notes, played by a Karplus-Strong 'session guitarist'
(or by Sleighride itself via MIDI), then run offline through the month's VST3s with
tools/rackhost. Output: per-track stems (24-bit WAV), MIDI parts, and a mixdown.

usage: make_ep.py OUTDIR [track numbers...]
"""
import sys, os, json, wave, subprocess
import numpy as np
import mido

SR = 44100
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
KIT = os.path.join(ROOT, 'days', '06', 'kit')
RH = os.environ.get('RACKHOST', '/home/user/rh')
B = '/home/user/build-{}/{}_artefacts/Release/VST3/{}.vst3'
PLUG = {n: B.format(d, n, n) for d, n in [('krampus', 'Krampus'), ('rewind', 'Rewind'), ('sleigh', 'Sleighride'),
        ('snow', 'Snowglobe'), ('stocking', 'Stocking'), ('tantrum', 'Tantrum'), ('tinsel', 'Tinsel')]}
rng = np.random.default_rng(22)

NAMES = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
def n(s):
    if isinstance(s, int): return s
    p = NAMES[s[0]]; i = 1
    while i < len(s) and s[i] in '#b': p += 1 if s[i] == '#' else -1; i += 1
    return 12 * (int(s[i:]) + 1) + p
def hz(m): return 440.0 * 2 ** ((m - 69) / 12)

# ---------------------------------------------------------------- io
def read_wav(path):
    w = wave.open(path); fr = w.readframes(w.getnframes()); ch = w.getnchannels(); sw = w.getsampwidth()
    if sw == 2: a = np.frombuffer(fr, '<i2').astype(np.float32) / 32768
    elif sw == 3:
        b = np.frombuffer(fr, np.uint8).reshape(-1, 3)
        a = (b[:, 0].astype(np.int32) | (b[:, 1].astype(np.int32) << 8) | (b[:, 2].astype(np.int32) << 16))
        a = np.where(a >= 1 << 23, a - (1 << 24), a).astype(np.float32) / (1 << 23)
    else: raise ValueError(sw)
    a = a.reshape(-1, ch)
    return a if ch == 2 else np.repeat(a, 2, axis=1)

def write_wav(path, x, bits=24):
    x = np.clip(x, -1, 1)
    if x.ndim == 1: x = np.stack([x, x], 1)
    w = wave.open(path, 'wb'); w.setnchannels(2); w.setframerate(SR)
    if bits == 16:
        w.setsampwidth(2); w.writeframes((x * 32767).astype('<i2').tobytes())
    else:
        w.setsampwidth(3); v = (x * 8388607).astype(np.int32).reshape(-1)
        b = np.empty((v.size, 3), np.uint8); b[:, 0] = v & 255; b[:, 1] = (v >> 8) & 255; b[:, 2] = (v >> 16) & 255
        w.writeframes(b.tobytes())
    w.close()

def rack(inp, out, chain, length=None, tail=0.0):
    """chain: list of (plugin, {param: value}, midi_or_None)"""
    cmd = [RH]
    cmd += ['--in', inp] if inp else ['--len', str(length)]
    cmd += ['--out', out, '--tail', str(tail)]
    for plug, params, midi in chain:
        cmd += ['--plugin', PLUG[plug]]
        for k, v in params.items(): cmd += ['--param', f'{k}={v}']
        if midi: cmd += ['--midi', midi]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode: print(r.stderr); raise SystemExit('rackhost failed')
    print('   ', r.stderr.strip().splitlines()[-1])
    return read_wav(out)

# ---------------------------------------------------------------- instruments
def ks(m, dur, decay=0.996, bright=0.6, amp=1.0, pick=None):
    """Karplus-Strong pluck, tuned exactly by resampling."""
    f = hz(m); N = max(2, int(round(SR / f))); fN = SR / (N + 0.5)
    L = int(dur * SR * f / fN) + N + 2
    y = np.zeros(L, np.float32)
    ex = rng.uniform(-1, 1, N).astype(np.float32)
    for _ in range(int((1 - bright) * 6)): ex = 0.5 * (ex + np.roll(ex, 1))
    if pick: ex *= np.sin(np.pi * np.arange(N) / N) ** 0.3
    ex -= ex.mean()
    y[:N] = ex; y[N] = ex[-1]
    k = N + 1
    while k < L:
        e = min(L, k + N)
        y[k:e] = decay * 0.5 * (y[k - N:e - N] + y[k - N - 1:e - N - 1])
        k = e
    out_len = int(dur * SR)
    t = np.arange(out_len) * (f / fN)
    z = np.interp(t, np.arange(L), y).astype(np.float32)
    fade = min(out_len, int(0.012 * SR)); z[-fade:] *= np.linspace(1, 0, fade)
    return z * amp

def place(buf, x, t):
    i = max(0, int(t * SR)); e = min(len(buf), i + len(x))
    if e > i: buf[i:e] += x[:e - i]

class Song:
    def __init__(s, name, bpm, bars, beats_per_bar=4):
        s.name, s.bpm, s.bars, s.bpb = name, bpm, bars, beats_per_bar
        s.spb = 60 / bpm; s.len = bars * beats_per_bar * s.spb
        s.parts = {}   # part -> list of (beat, dur_beats, midi, vel)
    def t(s, beat): return beat * s.spb
    def add(s, part, beat, dur, note, vel=100): s.parts.setdefault(part, []).append((beat, dur, n(note), vel))
    def buf(s, extra=0.0): return np.zeros(int((s.len + extra) * SR), np.float32)

    def write_midi(s, part, path, extra=None, chan=0):
        mf = mido.MidiFile(ticks_per_beat=480); tr = mido.MidiTrack(); mf.tracks.append(tr)
        tr.append(mido.MetaMessage('set_tempo', tempo=mido.bpm2tempo(s.bpm), time=0))
        tr.append(mido.MetaMessage('track_name', name=part, time=0))
        ev = []
        for b, d, m, v in s.parts.get(part, []):
            ev.append((int(round(b * 480)), 1, mido.Message('note_on', note=m, velocity=v, channel=chan)))
            ev.append((int(round((b + d) * 480)), 0, mido.Message('note_off', note=m, velocity=0, channel=chan)))
        for tick, msg in (extra or []): ev.append((tick, 2, msg))
        ev.sort(key=lambda e: (e[0], e[1]))
        last = 0
        for tick, _, msg in ev: tr.append(msg.copy(time=tick - last)); last = tick
        mf.save(path)

def drums(song, hits, extra=0.0):
    """hits: list of (beat, sample_name, gain, pan)"""
    cache = {}
    L = int((song.len + extra) * SR); out = np.zeros((L, 2), np.float32)
    for b, name, g, pan in hits:
        if name not in cache:
            f = [x for x in os.listdir(KIT) if name.lower() in x.lower()][0]
            cache[name] = read_wav(os.path.join(KIT, f))[:, 0]
        x = cache[name] * g
        i = int(song.t(b) * SR); e = min(L, i + len(x))
        if e <= i: continue
        lg, rg = np.cos((pan + 1) * np.pi / 4), np.sin((pan + 1) * np.pi / 4)
        out[i:e, 0] += x[:e - i] * lg * 1.414; out[i:e, 1] += x[:e - i] * rg * 1.414
    return out

def human(b, amt=0.012): return b + rng.normal(0, amt)

def onepole_lp(x, fc):
    a = np.exp(-2 * np.pi * fc / SR); y = np.empty_like(x); z = 0.0
    # vectorised via lfilter-free recursion in chunks would be overkill; scipy if present
    try:
        from scipy.signal import lfilter
        return lfilter([1 - a], [1, -a], x, axis=0).astype(np.float32)
    except ImportError:
        for i in range(len(x)): z = (1 - a) * x[i] + a * z; y[i] = z
        return y

def stereo(x, pan=0.0, width_ms=0.0):
    lg, rg = np.cos((pan + 1) * np.pi / 4) * 1.414, np.sin((pan + 1) * np.pi / 4) * 1.414
    r = x if not width_ms else np.concatenate([np.zeros(int(width_ms * SR / 1000), np.float32), x])[:len(x)]
    return np.stack([x * lg, r * rg], 1)

def fit(x, L):
    if len(x) >= L: return x[:L]
    return np.concatenate([x, np.zeros((L - len(x),) + x.shape[1:], np.float32)])

def peak_norm(x, db): return x * (10 ** (db / 20) / (np.abs(x).max() + 1e-9))

def master(mix):
    # gentle glue: soft-knee limiter with 5 ms attack, 120 ms release, then ceiling
    env = np.abs(mix).max(1)
    g = np.ones_like(env); thr = 0.7
    a_att, a_rel = np.exp(-1 / (0.005 * SR)), np.exp(-1 / (0.12 * SR))
    try:
        # coarse block-wise envelope for speed
        blk = 64; nb = len(env) // blk + 1
        pk = np.pad(env, (0, nb * blk - len(env))).reshape(nb, blk).max(1)
        gb = np.ones(nb); cur = 1.0
        for i, p in enumerate(pk):
            want = min(1.0, thr / p) if p > 0 else 1.0
            cur = want if want < cur else cur + (want - cur) * (1 - a_rel ** blk)
            gb[i] = cur
        g = np.repeat(gb, blk)[:len(env)]
        g = np.convolve(g, np.ones(blk) / blk, mode='same')
    except Exception: pass
    y = mix * g[:, None]
    y = np.tanh(y * 1.2) / np.tanh(1.2)
    return peak_norm(y, -0.8)

# ---------------------------------------------------------------- tracks
def power(song, part, beat, dur, root, vel=100, mute=False, fifth=True):
    r = n(root)
    for i, iv in enumerate([0, 7, 12] if fifth else [0, 12]):
        song.add(part, beat + i * 0.012, dur, r + iv, vel - (20 if mute else 0))

def render_ks(song, part, extra=0.0, decay=0.996, bright=0.6, mute_decay=None, amp=0.35, swing=0.0):
    out = song.buf(extra)
    for b, d, m, v in song.parts.get(part, []):
        dd = decay if (mute_decay is None or v >= 90) else mute_decay
        bb = b + (swing if (b * 2) % 2 == 1 else 0)
        place(out, ks(m, song.t(d) + (0.05 if dd == decay else 0.0), dd, bright, amp * v / 127), song.t(human(bb, 0.004)))
    return out

def track1(W):
    """Krampus Is Coming: 150 bpm E minor. Riff rock with a carol where the chorus should be."""
    s = Song('Krampus Is Coming', 150, 52)
    riff = [(0, 'E2', 1), (0.5, 'E2', 1), (1, 'G2', 0), (1.5, 'E2', 1), (2, 'A2', 0), (2.5, 'E2', 1), (3, 'A#2', 0), (3.5, 'B2', 0)]
    riff2 = [(0, 'E2', 1), (0.5, 'E2', 1), (0.75, 'E2', 1), (1, 'D3', 0), (2, 'E2', 1), (2.5, 'C3', 0), (3, 'B2', 0)]
    # God Rest Ye Merry Gentlemen (trad., public domain), E minor
    melA = [('E4', 1), ('E4', 1), ('B4', 1), ('B4', 1), ('A4', 1), ('G4', 1), ('F#4', 1), ('E4', 1), ('D4', 1), ('E4', 1), ('F#4', 1), ('G4', 1), ('A4', 1), ('B4', 3)]
    melB = [('B4', 1), ('C5', 1), ('B4', 1), ('A4', 1), ('G4', 1), ('F#4', 1), ('E4', 1), ('D4', 1), ('E4', 1), ('F#4', 1), ('G4', 1), ('A4', 1), ('B4', 2), ('E5', 2)]
    chorus_chords = ['E2', 'D3', 'C3', 'B2', 'E2', 'D3', 'C3', 'B2']
    def chorus(bar0):
        bb = bar0 * 4
        for mel in (melA, melB):
            for note, d in mel: s.add('lead', bb, d * 0.95, note, 110); bb += d
        for i, c in enumerate(chorus_chords):
            b0 = (bar0 + i) * 4
            power(s, 'gtr', b0, 2.9, c, 112)
            power(s, 'gtr', b0 + 3, 0.4, c, 80, True); power(s, 'gtr', b0 + 3.5, 0.4, c, 80, True)
            for k in range(8): s.add('bass', b0 + k * 0.5, 0.45, n(c) - 12, 105 if k % 2 == 0 else 90)
    def riffbar(bar, r):
        for b, note, mute in r:
            power(s, 'gtr', bar * 4 + b, 0.45 if mute else 0.9, note, 100, bool(mute))
            s.add('bass', bar * 4 + b, 0.45, n(note) - 12, 100)
    sec = []  # (bar, kind)
    for b in range(4): riffbar(b, riff if b % 2 == 0 else riff2)                 # intro: guitar alone
    for b in range(4, 12): riffbar(b, riff if b % 2 == 0 else riff2)            # verse
    chorus(12)                                                                    # chorus 12-19
    for b in range(20, 28): riffbar(b, riff2 if b % 2 == 0 else riff)           # verse 2
    chorus(28)                                                                    # chorus 28-35
    # breakdown: half-time chugs with the octave-up screaming
    for b in range(36, 44):
        for k in range(8): power(s, 'gtr', b * 4 + k * 0.5, 0.4, 'E2', 100, k % 4 != 0)
        s.add('bass', b * 4, 3.9, 'E1', 110)
    chorus(44)                                                                    # last chorus 44-51
    power(s, 'gtr', 52 * 4 - 0.01, 6, 'E2', 120)  # final hit rings
    s.add('bass', 52 * 4, 6, 'E1', 115)
    # drums
    H = []
    for bar in range(4, 52):
        b0 = bar * 4; half = 36 <= bar < 44; ch = (12 <= bar < 20) or (28 <= bar < 36) or bar >= 44
        if half:
            H += [(b0, 'Chimney', 1, 0), (b0 + 2, 'Cracker', 1, 0.05), (b0 + 1.5, 'Coal Lump', .8, 0)]
            H += [(b0 + k, 'Tinsel Hat Open' if k == 3 else 'Tinsel Hat', .5, -0.3) for k in range(4)]
        else:
            for k in range(4):
                H.append((b0 + k, 'Chimney' if k in (0, 2) else 'Cracker', 1.0 if k in (0, 2) else 0.95, 0))
                if k == 2: H.append((b0 + 2.5, 'Coal Lump', .7, 0))
            hat = 'Tinsel Hat Open' if ch else 'Tinsel Hat'
            H += [(b0 + k * 0.5, hat if k % 2 else 'Tinsel Hat', .45 if k % 2 else .6, -0.3) for k in range(8)]
            if ch: H += [(b0 + k, 'Sleigh Bells', .35, 0.5) for k in range(4)]
        if bar in (11, 19, 27, 35, 43): H += [(b0 + 2 + k * 0.25, 'Mince Pie' if k < 2 else 'Sprout Tom', .8, (-.4 + k * .25)) for k in range(4)]
        if bar in (12, 28, 44, 36): H += [(b0, 'Ho Ho Hit', .7, 0), (b0, 'Santa Sub', .8, 0)]
    H += [(52 * 4, 'Ho Ho Hit', .9, 0), (52 * 4, 'Santa Sub', 1, 0), (52 * 4, 'Church Bell', .8, 0)]
    extra = 6.0
    stems = {}
    stems['Drums'] = drums(s, H, extra)
    di = render_ks(s, 'gtr', extra, decay=0.998, bright=0.75, mute_decay=0.93, amp=0.4)
    write_wav(f'{W}/t1_gtr_di.wav', di)
    L = rack(f'{W}/t1_gtr_di.wav', f'{W}/t1_gtrL.wav', [('Krampus', {'Fuzz': '0.72', 'Octave Up': '0.15', 'Sub': '0.2', 'Tone': '0.5', 'Gate': '0.35', 'Level': '-6'}, None), ('Snowglobe', {'Size': '0.4', 'Mix': '0.12', 'Shimmer': '0'}, None)])
    di2 = render_ks(s, 'gtr', extra, decay=0.998, bright=0.7, mute_decay=0.93, amp=0.4)   # double-tracked take
    write_wav(f'{W}/t1_gtr_di2.wav', di2)
    R = rack(f'{W}/t1_gtr_di2.wav', f'{W}/t1_gtrR.wav', [('Krampus', {'Fuzz': '0.66', 'Octave Up': '0.05', 'Sub': '0.3', 'Tone': '0.45', 'Gate': '0.35', 'Level': '-6'}, None), ('Snowglobe', {'Size': '0.4', 'Mix': '0.12', 'Shimmer': '0'}, None)])
    stems['Rhythm Guitars'] = np.stack([L[:, 0] * 0.9 + R[:, 0] * 0.1, R[:, 1] * 0.9 + L[:, 1] * 0.1], 1)
    lead = render_ks(s, 'lead', extra, decay=0.9993, bright=0.8, amp=0.45)
    write_wav(f'{W}/t1_lead_di.wav', lead)
    stems['Lead Guitar'] = rack(f'{W}/t1_lead_di.wav', f'{W}/t1_lead.wav', [('Krampus', {'Fuzz': '0.85', 'Octave Up': '0.7', 'Sub': '0', 'Tone': '0.62', 'Gate': '0.1', 'Level': '-6'}, None), ('Snowglobe', {'Size': '0.7', 'Mix': '0.25', 'Shimmer': '0.25'}, None)])
    bass = render_ks(s, 'bass', extra, decay=0.997, bright=0.35, amp=0.6)
    bass = onepole_lp(bass, 900) * 1.5 + onepole_lp(np.tanh(bass * 3), 2500) * 0.25
    stems['Bass'] = stereo(bass)
    gains = {'Drums': -6, 'Rhythm Guitars': -9, 'Lead Guitar': -9.5, 'Bass': -8}
    return s, stems, gains, {'gtr': 'Rhythm guitar', 'lead': 'Lead guitar', 'bass': 'Bass'}, H

def track2(W):
    """Sleighride at 3AM: 104 bpm A minor synthwave. Jingle Bells, but sad and on a motorway."""
    s = Song('Sleighride at 3AM', 104, 56)
    prog = [('A2', [57, 60, 64, 69]), ('F2', [53, 57, 60, 65]), ('C3', [55, 60, 64, 67]), ('G2', [55, 59, 62, 67])]
    for bar in range(4, 52):
        root, ch = prog[bar % 4]
        for m in ch: s.add('arp', bar * 4, 3.98, m, 90)
        s.add('bass', bar * 4, 0.45, root, 110)
        for k in range(1, 8): s.add('bass', bar * 4 + k * 0.5, 0.4, n(root) + (12 if k in (3, 6) else 0), 85)
    for bar in range(0, 56):
        root, ch = prog[bar % 4]
        for m in ch[1:]: s.add('pad', bar * 4, 3.9, m - 12 + 12, 70)
    # Jingle Bells (trad., public domain) as a slow, sad hook
    hook = [('E5', 1), ('E5', 1), ('E5', 2), ('E5', 1), ('E5', 1), ('E5', 2), ('E5', 1), ('G5', 1), ('C5', 1.5), ('D5', .5), ('E5', 4),
            ('F5', 1), ('F5', 1), ('F5', 1.5), ('F5', .5), ('F5', 1), ('E5', 1), ('E5', 1), ('E5', .5), ('E5', .5), ('E5', 1), ('D5', 1), ('D5', 1), ('E5', 1), ('D5', 2), ('G5', 2)]
    def hookat(bar, oct=0):
        b = bar * 4
        for note, d in hook: s.add('lead', b, d * 0.97, n(note) + oct, 105); b += d
    hookat(16, -12); hookat(24, -12); hookat(36, 0); hookat(44, 0)
    H = []
    for bar in range(8, 52):
        b0 = bar * 4; big = bar >= 36
        for k in range(4):
            H.append((b0 + k, 'Chimney' if k in (0, 2) else 'Grinch Clap', 1 if k in (0, 2) else .8, 0))
        if big or bar >= 16:
            H += [(b0 + k * 0.5 + 0.5, 'Tinsel Hat', .5, .3) for k in range(0, 8, 2)]
            H += [(b0 + k * 0.25, 'Tinsel Hat', .22, .3) for k in range(16) if k % 2]
        if bar % 8 == 7: H += [(b0 + 3 + k * 0.25, 'Sprout Tom', .7, -.3 + k * .2) for k in range(4)]
        if bar % 8 == 0: H += [(b0, 'Santa Sub', .7, 0), (b0, 'Sleigh Bells', .4, -.5)]
    H += [(52 * 4, 'Bauble', .8, 0), (52 * 4, 'Santa Sub', .7, 0)]
    extra = 6.0
    W2 = f'{W}/t2'
    s.write_midi('arp', f'{W2}_arp.mid'); s.write_midi('bass', f'{W2}_bass.mid'); s.write_midi('pad', f'{W2}_pad.mid')
    stems = {}
    stems['Drums'] = drums(s, H, extra)
    stems['Sleighride Arp'] = rack(None, f'{W2}_arp.wav', [('Sleighride', {'Wave': 'Square', 'Arp': 'On', 'Arp Mode': 'Up', 'Arp Rate': '1/16', 'Arp Octaves': '2', 'Arp Gate': '0.4', 'Tempo': '104', 'Cutoff': '0.5', 'Resonance': '0.45', 'Filter Env': '0.5', 'Decay': '0.2', 'Sustain': '0.2', 'Jingle': '0.25', 'Echo': '0.35', 'Level': '-8'}, f'{W2}_arp.mid'), ('Tinsel', {'Mode': 'Chorus', 'Mix': '0.4'}, None)], length=s.len, tail=extra)
    stems['Sleighride Pad'] = rack(None, f'{W2}_pad.wav', [('Sleighride', {'Wave': 'Saw', 'Arp': 'Off', 'Detune': '0.6', 'Sherry': '0.25', 'Cutoff': '0.35', 'Resonance': '0.2', 'Filter Env': '0.1', 'Attack': '0.6', 'Decay': '0.5', 'Sustain': '0.8', 'Release': '0.8', 'Jingle': '0', 'Echo': '0.1', 'Level': '-10'}, f'{W2}_pad.mid'), ('Snowglobe', {'Size': '0.85', 'Mix': '0.4', 'Shimmer': '0.3'}, None)], length=s.len, tail=extra)
    stems['Sleighride Bass'] = rack(None, f'{W2}_bass.wav', [('Sleighride', {'Wave': 'Saw', 'Arp': 'Off', 'Detune': '0.1', 'Sub': '0.7', 'Cutoff': '0.28', 'Resonance': '0.3', 'Filter Env': '0.4', 'Attack': '0.003', 'Decay': '0.25', 'Sustain': '0.5', 'Release': '0.1', 'Jingle': '0', 'Echo': '0', 'Sherry': '0', 'Level': '-6'}, f'{W2}_bass.mid')], length=s.len, tail=extra)
    lead = render_ks(s, 'lead', extra, decay=0.9993, bright=0.65, amp=0.5)
    write_wav(f'{W2}_lead_di.wav', lead)
    stems['Lead Guitar'] = rack(f'{W2}_lead_di.wav', f'{W2}_lead.wav', [('Tinsel', {'Mode': 'Vibrato', 'Rate': '0.35', 'Depth': '0.35', 'Wow': '0.5', 'Age': '0.5', 'Mix': '1'}, None), ('Snowglobe', {'Size': '0.8', 'Mix': '0.38', 'Shimmer': '0.4'}, None)])
    gains = {'Drums': -7, 'Sleighride Arp': -12, 'Sleighride Pad': -15, 'Sleighride Bass': -9, 'Lead Guitar': -9}
    return s, stems, gains, {'arp': 'Arp chords', 'pad': 'Pad', 'bass': 'Bass', 'lead': 'Lead guitar'}, H

def track3(W):
    """Tantrum in the Grotto: 116 bpm D funk. The guitarist keeps having a tantrum."""
    s = Song('Tantrum in the Grotto', 116, 48)
    D9 = ['D3', 'F#3', 'C4', 'E4']; G13 = ['G2', 'F3', 'B3', 'E4']
    for bar in range(2, 46):
        ch = D9 if (bar // 2) % 2 == 0 else G13
        b0 = bar * 4
        for k in range(16):
            stab = k in (0, 3, 6, 10, 14) if bar % 2 == 0 else k in (2, 6, 9, 12)
            loud = stab and (bar >= 10) and k in (6, 14)
            for j, m in enumerate(ch):
                s.add('gtr', b0 + k * 0.25 + j * 0.006, 0.2 if stab else 0.08, m, (124 if loud else 100) if stab else 60)
    bassline = [(0, 'D2', .4), (.75, 'D2', .2), (1.5, 'D3', .2), (2, 'A1', .4), (2.75, 'C2', .2), (3, 'C#2', .4), (3.5, 'D2', .3)]
    bass_g = [(0, 'G1', .4), (.75, 'G1', .2), (1.5, 'G2', .2), (2, 'D2', .4), (2.75, 'F2', .2), (3, 'F#2', .4), (3.5, 'G2', .3)]
    for bar in range(4, 46):
        for b, note, d in (bassline if (bar // 2) % 2 == 0 else bass_g): s.add('bass', bar * 4 + b, d, note, 110)
    # Deck the Halls (trad., public domain), D major-ish
    deck = [('A4', 1.5), ('G4', .5), ('F#4', 1), ('E4', 1), ('D4', 1), ('E4', 1), ('F#4', 1), ('D4', 1),
            ('E4', .5), ('F#4', .5), ('G4', .5), ('E4', .5), ('F#4', 1.5), ('E4', .5), ('D4', 1), ('C#4', 1), ('D4', 4)]
    def deckat(bar, oct=12):
        b = bar * 4
        for note, d in deck: s.add('lead', b, d * 0.9, n(note) + oct, 112); b += d
    deckat(14); deckat(18); deckat(30); deckat(34)
    H = []
    for bar in range(4, 46):
        b0 = bar * 4
        H += [(b0, 'Chimney', 1, 0), (b0 + 1.75, 'Coal Lump', .6, 0), (b0 + 2.5, 'Chimney', .8, 0), (b0 + 1, 'Wet Sprout', .9, .05), (b0 + 3, 'Wet Sprout', .9, .05)]
        H += [(b0 + k * 0.25, 'Tinsel Hat', .55 if k % 2 == 0 else .3, -.35) for k in range(16)]
        if bar % 4 == 3: H += [(b0 + 3.5, 'Tinsel Hat Open', .5, -.35), (b0 + 3.75, 'Snowball', .6, .3)]
        if bar >= 12: H += [(b0 + 0.5, 'Reindeer', .5, .4), (b0 + 2.25, 'Reindeer', .4, .4)]
        if bar in (12, 28): H += [(b0, 'Ho Ho Hit', .8, 0)]
    H += [(46 * 4, 'Ho Ho Hit', .9, 0), (46 * 4, 'Chimney', 1, 0)]
    extra = 4.0
    stems = {}
    stems['Drums'] = drums(s, H, extra)
    di = render_ks(s, 'gtr', extra, decay=0.99, bright=0.8, amp=0.35)
    write_wav(f'{W}/t3_gtr_di.wav', di)
    stems['Funk Guitar (Tantrum)'] = rack(f'{W}/t3_gtr_di.wav', f'{W}/t3_gtr.wav', [('Tantrum', {'Temper': '-17', 'Mood': 'Surprise Me', 'Fit Length': '380', 'Sulk': '500', 'Cooldown': '900', 'Mix': '1'}, None), ('Tinsel', {'Mode': 'Chorus', 'Rate': '0.6', 'Depth': '0.3', 'Mix': '0.35'}, None)])
    lead = render_ks(s, 'lead', extra, decay=0.9992, bright=0.75, amp=0.45)
    write_wav(f'{W}/t3_lead_di.wav', lead)
    stems['Lead Guitar'] = rack(f'{W}/t3_lead_di.wav', f'{W}/t3_lead.wav', [('Krampus', {'Fuzz': '0.45', 'Octave Up': '0.55', 'Sub': '0', 'Tone': '0.6', 'Gate': '0.1', 'Level': '-8'}, None), ('Tinsel', {'Mode': 'Vibrato', 'Rate': '0.5', 'Depth': '0.15', 'Mix': '1'}, None), ('Snowglobe', {'Size': '0.5', 'Mix': '0.2', 'Shimmer': '0'}, None)])
    bass = render_ks(s, 'bass', extra, decay=0.996, bright=0.5, amp=0.6)
    bass = onepole_lp(bass, 1400) * 1.4 + onepole_lp(np.tanh(bass * 4), 3500) * 0.2
    stems['Bass'] = stereo(bass)
    gains = {'Drums': -6.5, 'Funk Guitar (Tantrum)': -10, 'Lead Guitar': -10, 'Bass': -8}
    return s, stems, gains, {'gtr': 'Funk guitar', 'lead': 'Lead guitar', 'bass': 'Bass'}, H

def track4(W):
    """It Was You All Along: 3/4, 66 bpm, D major. One take into the looper, then the past folds in."""
    s = Song('It Was You All Along', 66, 42, beats_per_bar=3)
    chords = [['D3', 'A3', 'D4', 'F#4'], ['D3', 'A3', 'D4', 'F#4'], ['D3', 'A3', 'D4', 'F#4'], ['D3', 'A3', 'D4', 'F#4'],
              ['A2', 'E3', 'A3', 'C#4'], ['A2', 'E3', 'A3', 'C#4'], ['D3', 'A3', 'D4', 'F#4'], ['D3', 'A3', 'D4', 'F#4']]
    pattern = [0, 1, 2, 3, 2, 1]
    for bar in range(8):
        for k, idx in enumerate(pattern): s.add('loopgtr', 2 * 3 + bar * 3 + k * 0.5, 1.4, chords[bar][idx], 95 if k else 105)
    # Silent Night (trad., public domain), first eight bars
    sn = [('A4', 1.5), ('B4', .5), ('A4', 1), ('F#4', 3), ('A4', 1.5), ('B4', .5), ('A4', 1), ('F#4', 3), ('E5', 2), ('E5', 1), ('C#5', 3), ('D5', 2), ('D5', 1), ('A4', 3)]
    def snat(bar, oct=0):
        b = bar * 3
        for note, d in sn: s.add('bell', b, d * 0.9, n(note) + oct, 90); b += d
    snat(18); snat(26, 12)
    for bar in range(10, 42):
        c = chords[(bar - 2) % 8][0]
        s.add('bass', bar * 3, 2.9, n(c) - 12, 80)
    loop_start, loop_len = 2 * 3, 8 * 3   # in beats
    # Stocking is played by MIDI footswitch: tap = record, tap = play, then later a tap+hold to stop
    taps = [mido.Message('note_on', note=60, velocity=100), mido.Message('note_off', note=60, velocity=0)]
    ext = []
    for beat in (loop_start, loop_start + loop_len):
        tick = int(beat * 480) + 4
        ext += [(tick, taps[0]), (tick + 60, taps[1])]
    s.write_midi('loopgtr', f'{W}/t4_loop_taps.mid', extra=ext)
    # only keep the footswitch notes in the taps file
    mf = mido.MidiFile(f'{W}/t4_loop_taps.mid'); tr = mido.MidiTrack(); t = 0; out = mido.MidiFile(ticks_per_beat=480); out.tracks.append(tr)
    tr.append(mido.MetaMessage('set_tempo', tempo=mido.bpm2tempo(s.bpm), time=0)); acc = 0
    for tick, msg in sorted(ext, key=lambda e: e[0]): tr.append(msg.copy(time=tick - acc)); acc = tick
    out.save(f'{W}/t4_loop_taps.mid')
    s.write_midi('bell', f'{W}/t4_bell.mid')
    extra = 10.0
    stems = {}
    di = render_ks(s, 'loopgtr', extra, decay=0.9985, bright=0.55, amp=0.4)
    write_wav(f'{W}/t4_gtr_di.wav', di)
    g = rack(f'{W}/t4_gtr_di.wav', f'{W}/t4_gtr.wav', [
        ('Tinsel', {'Mode': 'Chorus', 'Rate': '0.4', 'Depth': '0.4', 'Wow': '0.4', 'Age': '0.4', 'Mix': '0.5'}, None),
        ('Stocking', {'Hear Input': 'On', 'Loop Level': '0'}, f'{W}/t4_loop_taps.mid'),
        ('Rewind', {'Past': '3', 'Grain Size': '180', 'Density': '14', 'Spray': '0.3', 'Pitch': '12', 'Octave Scatter': '0.3', 'Reverse': '0.4', 'Feedback': '0.3', 'Mix': '0.3'}, None),
        ('Snowglobe', {'Size': '0.82', 'Shimmer': '0.35', 'Mix': '0.42'}, None)])
    # fade the looper out over the final bars like pulling the volume knob down
    L = len(g); t_end = s.t(40 * 3); t0 = s.t(34 * 3)
    env = np.clip(1 - (np.arange(L) / SR - t0) / (t_end - t0), 0, 1) ** 1.5
    stems['Looped Guitar (Stocking + Rewind)'] = g * env[:, None]
    stems['Sleighride Bells'] = rack(None, f'{W}/t4_bell.wav', [
        ('Sleighride', {'Wave': 'FM Bell', 'Arp': 'Off', 'Detune': '0.2', 'Sub': '0', 'Sherry': '0.15', 'Cutoff': '0.7', 'Attack': '0.003', 'Decay': '0.8', 'Sustain': '0.2', 'Release': '0.9', 'Jingle': '0.15', 'Echo': '0.3', 'Level': '-8'}, f'{W}/t4_bell.mid'),
        ('Rewind', {'Past': '1.5', 'Grain Size': '250', 'Density': '10', 'Spray': '0.2', 'Pitch': '0', 'Reverse': '0.6', 'Feedback': '0.2', 'Mix': '0.35'}, None),
        ('Snowglobe', {'Size': '0.8', 'Shimmer': '0.35', 'Mix': '0.45'}, None)], length=s.len, tail=extra)
    bass = render_ks(s, 'bass', extra, decay=0.999, bright=0.2, amp=0.5)
    stems['Bass'] = stereo(onepole_lp(bass, 500) * 1.6)
    H = [(bar * 3 + k, 'Sleigh Bells', .18 if k else .26, .5) for bar in range(18, 34) for k in range(3)]
    H += [(bar * 3, 'Bauble', .3, -.4) for bar in range(26, 34, 2)] + [(40 * 3, 'Church Bell', .55, 0)]
    stems['Bells & Baubles'] = drums(s, H, extra)
    gains = {'Looped Guitar (Stocking + Rewind)': -8, 'Sleighride Bells': -12, 'Bass': -14, 'Bells & Baubles': -15}
    return s, stems, gains, {'loopgtr': 'Guitar (the one take)', 'bell': 'Bell melody', 'bass': 'Bass'}, H

TRACKS = {1: track1, 2: track2, 3: track3, 4: track4}

def drums_midi(song, hits, path):
    gm = {'Chimney': 36, 'Coal Lump': 35, 'Cracker': 38, 'Wet Sprout': 40, 'Tinsel Hat Open': 46, 'Tinsel Hat': 42, 'Sleigh Bells': 54,
          'Reindeer': 37, 'Bauble': 81, 'Church Bell': 53, 'Sprout Tom': 45, 'Mince Pie': 48, 'Grinch Clap': 39, 'Snowball': 56, 'Santa Sub': 34, 'Ho Ho Hit': 49}
    song.parts['drums'] = [(b, 0.1, gm[name], min(127, int(40 + 87 * min(1, g)))) for b, name, g, _ in hits]
    song.write_midi('drums', path, chan=9)

def build(outdir, which):
    W = os.path.join(outdir, 'work'); os.makedirs(W, exist_ok=True)
    meta = []
    for k in which:
        print(f'== track {k}')
        s, stems, gains, midiparts, hits = TRACKS[k](W)
        slug = f'{k:02d}'
        d = os.path.join(outdir, slug); os.makedirs(d, exist_ok=True)
        L = max(len(v) for v in stems.values())
        mix = np.zeros((L, 2), np.float32); info = []
        for name, x in stems.items():
            x = fit(x.astype(np.float32), L); x = peak_norm(x, gains[name])
            stems[name] = x; mix += x
        loud = np.nonzero(np.abs(mix).max(1) > 2e-3)[0]
        if len(loud): 
            L = min(L, loud[-1] + SR); mix = mix[:L]; fade = int(0.5 * SR); mix[-fade:] *= np.linspace(1, 0, fade)[:, None]
            for name in stems: stems[name] = stems[name][:L]; stems[name][-fade:] *= np.linspace(1, 0, fade)[:, None]
        m = master(mix)
        gain = (np.abs(m).max() + 1e-9) / (np.abs(mix).max() + 1e-9)   # approx: apply to stems so they still sum close
        for i, (name, x) in enumerate(stems.items()):
            fn = f'{slug} {s.name} - {i + 1} {name} [{s.bpm} bpm].wav'
            write_wav(os.path.join(d, fn), x * gain); info.append({'name': name, 'file': fn})
        write_wav(os.path.join(d, f'{slug} {s.name} (mix).wav'), m)
        md = os.path.join(d, 'midi'); os.makedirs(md, exist_ok=True)
        for part, label in midiparts.items(): s.write_midi(part, os.path.join(md, f'{slug} {label}.mid'))
        drums_midi(s, hits, os.path.join(md, f'{slug} Drums (GM map).mid'))
        meta.append({'n': k, 'title': s.name, 'bpm': s.bpm, 'sig': f'{s.bpb}/4', 'seconds': round(L / SR, 2), 'stems': info})
        print(f'   {s.name}: {L / SR:.1f}s')
    with open(os.path.join(outdir, 'meta.json'), 'w') as f: json.dump(meta, f, indent=2)

if __name__ == '__main__':
    out = sys.argv[1]; which = [int(x) for x in sys.argv[2:]] or [1, 2, 3, 4]
    build(out, which)
