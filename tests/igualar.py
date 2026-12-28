"""Iguala el volumen de todos los modelos y escribe src/dsp/Trims.h.

Uso: python tests/igualar.py [build/gsc_tests.exe]   (después hay que volver a compilar)
Toca la misma guitarra sintética por cada modelo y compara su volumen percibido con el objetivo, que es el que tenían los bloques en la 0.3.0.
"""
import os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np, scipy.io.wavfile as wf, scipy.signal as ss

SR = 48000; HERE = os.path.dirname(os.path.abspath(__file__)); TRIMS = os.path.join(HERE, '..', 'src', 'dsp', 'Trims.h')
EXE = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', 'build', 'gsc_tests.exe'))

def pluck(hz, seconds, rng):
    n = int(SR / hz); line = ss.lfilter([.35, .35, .3], 1, rng.uniform(-1, 1, n)); line -= line.mean(); out = np.empty(int(SR * seconds)); last = 0.0
    a, b = .5 + .2 * min(1, hz / 400), None; b = 1 - a
    x = np.zeros(len(out)); x[:n] = line                      # cuerda: retardo con un filtro suave en el lazo
    den = np.zeros(n + 2); den[0] = 1; den[n] = -.9965 * a; den[n + 1] = -.9965 * b
    return ss.lfilter([1], den, x)
def guitar():
    rng = np.random.default_rng(3); y = np.zeros(SR * 6)
    def put(at, hz, sec, g): p = pluck(hz, sec, rng); i = int(at * SR); m = min(len(p), len(y) - i); y[i:i + m] += g * p[:m]
    for k, chord in enumerate(((82.4, 123.5, 164.8, 207.7, 246.9, 329.6), (110, 164.8, 220, 277.2, 329.6), (146.8, 220, 293.7, 370))):
        for j, hz in enumerate(chord): put(k * 1.2 + j * .012, hz, 1.2, .5)
    for k, hz in enumerate((329.6, 392, 440, 493.9, 587.3, 659.3, 493.9, 392)): put(3.6 + k * .3, hz, .5, .8)
    y = ss.sosfilt(ss.butter(2, 4200, 'low', fs=SR, output='sos'), y); return .28 * y / np.abs(y).max()
def loud(y):                                                   # ponderación K aproximada y media de los tramos que suenan
    y = np.atleast_2d(y.T).T.astype(float); total = 0
    for ch in range(y.shape[1]):
        x = ss.sosfilt(ss.butter(2, 60, 'high', fs=SR, output='sos'), y[:, ch]); high = ss.sosfilt(ss.butter(1, 1700, 'high', fs=SR, output='sos'), x); x = x + .58 * high
        total = total + x ** 2
    w = total[:len(total) // 4800 * 4800].reshape(-1, 4800).mean(1); w = w[w > w.max() * 1e-3]; return 10 * np.log10(w.mean() / y.shape[1] + 1e-15)

def render(chain, tag, x):
    d = tempfile.gettempdir(); i, o = (os.path.join(d, f'gsc_{os.getpid()}_{tag}_{k}.wav') for k in 'io'); wf.write(i, SR, x.astype(np.float32))
    r = subprocess.run([EXE, 'pasar', i, o] + chain.split(), capture_output=True, text=True)
    if r.returncode: raise SystemExit(chain + ': ' + r.stdout + r.stderr)
    y = wf.read(o)[1]; os.remove(i); os.remove(o); return loud(y)

GUITAR = guitar()
# grupo: (objetivo en dB, cadenas de prueba con {} en lugar del modelo). Sin objetivo: el volumen del modelo 0.
JOBS = {
    'overdrive':  (-20.3, ['overdrive modelo={}']), 'distorsion': (-19.0, ['distorsion modelo={}']), 'fuzz': (-20.0, ['fuzz modelo={}']),
    'amp':        (-15.0, ['amp voz={} + cabina modelo=1 sala=0', 'amp voz={} + cabina modelo=3 sala=0']),
    'cabina':     (None, ['amp voz=0 + cabina modelo={} sala=0', 'amp voz=2 + cabina modelo={} sala=0']),
    'micro':      (None, ['amp voz=0 + cabina modelo=1 sala=0 tipo_micro={}', 'amp voz=2 + cabina modelo=2 sala=0 tipo_micro={}']),
    'reverb':     (-24.5, ['reverb mezcla=100 tipo={}']),
}

def main():
    text = open(TRIMS, encoding='utf-8').read()
    now = {g: [float(v.rstrip('f')) for v in re.search(r'constexpr float %s\[\] \{ (.*?) \}' % g, text).group(1).split(', ')] for g in JOBS}
    # Las cabinas y los micrófonos se miden a través de los amplis, así que se ajustan entre ellos y no contra una cifra.
    jobs = [(g, i, c.format(i)) for g in JOBS for i in range(len(now[g])) for c in JOBS[g][1]]
    with ThreadPoolExecutor(8) as pool: got = list(pool.map(lambda j: render(j[1][2], str(j[0]), GUITAR), enumerate(jobs)))
    level = {}
    for (g, i, _), y in zip(jobs, got): level.setdefault((g, i), []).append(y)
    worst = 0.0
    for g, (target, _) in JOBS.items():
        mean = [float(np.mean(level[g, i])) for i in range(len(now[g]))]; goal = mean[0] if target is None else target; off = [goal - m for m in mean]
        worst = max(worst, max(map(abs, off))); print(f'{g:11s}', ' '.join(f'{m:6.1f}' for m in mean), f'  objetivo {goal:.1f}')
        values = ', '.join(f'{n + o:.1f}f' for n, o in zip(now[g], off))
        text = re.sub(r'(constexpr float %s\[\] \{ ).*?( \})' % g, lambda m: m.group(1) + values + m.group(2), text)
    open(TRIMS, 'w', encoding='utf-8', newline='').write(text); print(f"mayor correccion: {worst:.1f} dB")

if __name__ == '__main__': main()
