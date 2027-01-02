"""Compares the two recordings of a shared race (tools/coop_run.ps1): where each car really was (in the copy that
runs it) against where the other copy showed it at the same moment (the shared clock, kept at conductor+0xF8BC).

  py -3 -P tools/coop_compare.py C:/GT4_cooptest/a

Per car: distance between the two (mean, 99%, worst, m), along and across its heading, heading difference
(degrees), and how unevenly the followed copy moved (jolt: the 99% frame-to-frame change of speed, m/s) beside
the real car's own.
"""
import math, struct, sys
import numpy as np

HEAD = struct.Struct("<4I")

def load(path):
    d = open(path, "rb").read()
    at, rows, clocks = 0, [], []
    while at + HEAD.size <= len(d):
        magic, frame, n, size = HEAD.unpack_from(d, at)
        if magic != 0x52544850:
            raise SystemExit("bad record")
        end = at + HEAD.size + 0x100 + n * size
        if end > len(d):
            break
        clocks.append(struct.unpack_from("<i", d, at + HEAD.size + 0xBC)[0])
        base = at + HEAD.size + 0x100
        rows.append([[*struct.unpack_from("<3f", d, base + i * size + 0x104),
                      *struct.unpack_from("<2f", d, base + i * size + 0x648),
                      struct.unpack_from("<f", d, base + i * size + 0x104 + 0x570)[0]] for i in range(n)])
        at = end
    return np.array(clocks), np.array(rows, dtype=np.float64)

root = sys.argv[1]
hc, h = load(root + "/host/trace.bin")
jc, j = load(root + "/join/trace.bin")
print(f"host {len(hc)} steps, clock {hc[0]}..{hc[-1]}; join {len(jc)} steps, clock {jc[0]}..{jc[-1]}; cars {h.shape[1]}")
n = h.shape[1]
def at_times(c, x, t):
    """the cars at times t: between the two steps around each (headings unwrapped first)"""
    x = x.copy()
    x[:, :, 5] = np.unwrap(x[:, :, 5], axis=0)
    k = np.clip(np.searchsorted(c, t), 1, len(c) - 1)
    f = ((t - c[k - 1]) / np.maximum(c[k] - c[k - 1], 1))[:, None, None]
    return x[k - 1] * (1 - f) + x[k] * f

def running(c, x):
    ok = np.r_[c[0] != 0, np.diff(c) > 0] & (c != 0)
    return c[ok], x[ok]
(hc, h), (jc, j) = running(hc, h), running(jc, j)
t = hc[(hc > max(hc[0], jc[0])) & (hc < min(hc[-1], jc[-1]))]
raw = h, j
h, j = at_times(hc, h, t), at_times(jc, j, t)
a = b = slice(None)
print("compared", len(t), "steps; step lengths (ms), 1%% to 99%%: host %.1f / %.1f, join %.1f / %.1f" % (*np.percentile(np.diff(hc) / 3, [1, 99]), *np.percentile(np.diff(jc) / 3, [1, 99])))
for who, c in ("host", hc), ("join", jc):
    gap = np.diff(c) / 3
    print(f"  {who}: {int((gap > 50).sum())} stalls over 50 ms, longest {gap.max():.0f} ms")
print(" car real in  half within  mean   99%  worst  along(mean) across(99%) heading(99%) height(99%)  jolt shown/real  speed")
for i in range(n):
    o = n - 1 if i == 0 else 0 if i == n - 1 else i
    H, J = h[a, i], j[b, o]
    real, shown = (J, H) if i == n - 1 else (H, J)
    d = shown[:, :2] - real[:, :2]
    s, c = np.sin(real[:, 5]), np.cos(real[:, 5])
    along, across = -s * d[:, 0] + c * d[:, 1], c * d[:, 0] + s * d[:, 1]
    dist = np.hypot(d[:, 0], d[:, 1])
    da = np.degrees(np.abs((shown[:, 5] - real[:, 5] + math.pi) % (2 * math.pi) - math.pi))
    jolt = lambda x: np.percentile(np.hypot(*np.diff(np.diff(x[:, :2], axis=0) * 60, axis=0).T), 99)
    q = lambda x: np.percentile(np.abs(x), 99)
    print(f"  {i}  {'join' if i == n-1 else 'host'}   {np.median(dist):5.2f}       {dist.mean():6.2f} {q(dist):6.2f} {dist.max():6.2f}   {along.mean():+6.2f}     {q(across):6.2f}      {q(da):6.2f}      {q(shown[:,2]-real[:,2]):6.2f}      {jolt(raw[i != n - 1][:, o if i != n - 1 else i]):5.2f} / {jolt(raw[i == n - 1][:, i if i != n - 1 else o]):5.2f}   {np.hypot(real[:,3],real[:,4]).mean()*3.6:4.0f} km/h")
d = h[:, 0, :2] - h[:, n - 1, :2]
near = np.hypot(d[:, 0], d[:, 1])
print(f"the players' cars, middle to middle: {near.min():.2f} m at the closest, {int((near < 4.5).sum())} steps within 4.5 m")
for who, x in ("host", h), ("join", j):
    v = np.diff(x[:, 0, 3:5], axis=0)
    w = np.diff(x[:, 0, 5])
    k = near[1:] < 4.5
    if k.any():
        print(f"  {who}'s own car while close: hardest knock {np.hypot(v[:, 0], v[:, 1])[k].max():.2f} m/s in a step, fastest turn {np.degrees(np.abs(w[k])).max() * 60:.0f} deg/s")
