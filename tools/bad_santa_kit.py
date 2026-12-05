"""Synthesises the Bad Santa Kit: 16 festive-ish drum one-shots, 24-bit-ish 16-bit WAV, 44.1 kHz.
Every sound is made from scratch here (oscillators, noise, filters). Run: python3 tools/bad_santa_kit.py OUTDIR"""
import numpy as np, wave, sys, os
SR = 44100
rng = np.random.default_rng(1225)

def t(d): return np.arange(int(SR*d))/SR
def env(d, a=0.001, k=8.0):
    x = t(d); e = np.exp(-x*k); att = np.clip(x/a, 0, 1); return e*att
def noise(d): return rng.uniform(-1, 1, int(SR*d))
def lp(x, fc):
    a = 1-np.exp(-2*np.pi*fc/SR); y = np.empty_like(x); s = 0.0
    for i, v in enumerate(x): s += a*(v-s); y[i] = s
    return y
def hp(x, fc): return x - lp(x, fc)
def bp(x, fc): return hp(lp(x, fc*1.5), fc/1.5)
def sweep(f0, f1, d, k=30.0):
    x = t(d); f = f1 + (f0-f1)*np.exp(-x*k); return np.sin(2*np.pi*np.cumsum(f)/SR)
def sat(x, k): return np.tanh(x*k)/np.tanh(k)
def norm(x, peak=0.95): m = np.max(np.abs(x)) or 1; return x/m*peak
def fade(x, ms=4):
    n = int(SR*ms/1000); x = x.copy(); x[-n:] *= np.linspace(1, 0, n); return x
def mix(*parts):
    n = max(len(p) for p in parts); out = np.zeros(n)
    for p in parts: out[:len(p)] += p
    return out
def bell(f, d, k=3.0, partials=((1,1),(2.76,.5),(5.4,.25),(8.93,.12))):
    x = t(d); return sum(a*np.sin(2*np.pi*f*r*x)*np.exp(-x*k*r**.5) for r, a in partials)

S = {}
# 1. Chimney Kick: deep, round, with a sooty thud
S['01 Chimney Kick'] = mix(sweep(170, 46, .7, 28)*env(.7, k=5), lp(noise(.03), 2500)*env(.03, k=120)*.6)
# 2. Coal Lump Kick: short and hard, the naughty-list kick
S['02 Coal Lump Kick'] = sat(sweep(260, 55, .35, 45)*env(.35, k=11), 3.5)
# 3. Cracker Snare: a christmas-cracker bang over a tight snare
sn = mix(sweep(330, 180, .25, 40)*env(.25, k=22)*.7, bp(noise(.3), 3500)*env(.3, k=13))
S['03 Cracker Snare'] = mix(sn, hp(noise(.012), 4000)*1.8)
# 4. Wet Sprout Snare: a soggy, gated snare
S['04 Wet Sprout Snare'] = mix(sweep(240, 150, .18, 30)*env(.18, k=20)*.6, lp(noise(.18), 1800)*env(.18, k=18)*1.2)
# 5. Tinsel Hat (closed)
S['05 Tinsel Hat'] = hp(noise(.06), 8000)*env(.06, k=70)
# 6. Tinsel Hat (open)
S['06 Tinsel Hat Open'] = hp(noise(.5), 7000)*env(.5, k=7)
# 7. Sleigh Bells: a jangle of tiny bells
jingle = np.zeros(int(SR*.6))
for i in range(14):
    off = int(SR*rng.uniform(0, .07)); f = rng.uniform(2800, 5200)
    b = bell(f, .5, k=9, partials=((1,1),(1.5,.4),(2.3,.3)))*rng.uniform(.3, 1)
    jingle[off:off+len(b)] += b[:len(jingle)-off]
S['07 Sleigh Bells'] = hp(jingle, 1500)
# 8. Reindeer Hoof: woody clop
S['08 Reindeer Hoof'] = mix(sweep(900, 500, .08, 60)*env(.08, k=60), bp(noise(.04), 1200)*env(.04, k=90)*.8)
# 9. Bauble Clink: a glass bauble tap
S['09 Bauble Clink'] = bell(2093, 1.2, k=4, partials=((1,1),(2.32,.6),(4.25,.4),(6.63,.2)))
# 10. Church Bell Hit
S['10 Church Bell'] = bell(196, 4.0, k=.9, partials=((.5,.6),(1,1),(1.19,.6),(1.5,.5),(2,.4),(2.5,.25),(3,.2),(4.2,.1)))
# 11. Brussels Sprout Tom (low)
S['11 Sprout Tom Low'] = sweep(140, 90, .6, 12)*env(.6, k=6)
# 12. Mince Pie Tom (high)
S['12 Mince Pie Tom High'] = sweep(260, 170, .45, 14)*env(.45, k=8)
# 13. Grinch Clap: four slightly-off hands
clap = np.zeros(int(SR*.4))
for i, off in enumerate([0, .008, .019, .031]):
    n = bp(noise(.35), 1400)*env(.35, k=14 if i == 3 else 60); o = int(SR*off); clap[o:o+len(n)] += n[:len(clap)-o]
S['13 Grinch Clap'] = clap
# 14. Snowball Snap: a finger-snap crunch
S['14 Snowball Snap'] = mix(bp(noise(.08), 2500)*env(.08, k=50), lp(noise(.2), 600)*env(.2, k=25)*.4)
# 15. Santa Sub Boom: an 808-style sub that goes on far too long
S['15 Santa Sub Boom'] = sat(sweep(90, 43, 2.2, 6)*env(2.2, k=1.6), 1.6)
# 16. Ho Ho Hit: a formant-ish "HO" stab, synthesised
x = t(.5); f0 = 110*(1-.08*x)
glott = np.sign(np.sin(2*np.pi*np.cumsum(f0)/SR))*.5 + noise(.5)*.08
ho = sum(bp(glott, f)*g for f, g in ((500, 1), (850, .6), (2600, .15)))
S['16 Ho Ho Hit'] = ho*env(.5, a=.02, k=6)

def write(path, x):
    x = fade(norm(x)); d = (x*32767).astype('<i2')
    with wave.open(path, 'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(d.tobytes())

if __name__ == '__main__':
    out = sys.argv[1]; os.makedirs(out, exist_ok=True)
    for name, x in S.items(): write(os.path.join(out, f'Bad Santa {name[3:]}.wav'.replace('Bad Santa ', f'{name[:2]} ')), x)
    print(len(S), 'samples written to', out)
