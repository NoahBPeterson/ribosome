# Where the editor's blue joint orbs are in a screenshot: clusters of saturated light-blue pixels in the stage area.
import sys, numpy as np
from PIL import Image
a = np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(int); h, w, _ = a.shape
r, g, b = a[..., 0], a[..., 1], a[..., 2]
m = (b > 200) & (b - r > 70) & (b - g > 40) & (r > 60)
m[:, :int(w * 0.36)] = False; m[:int(h * 0.15)] = False; m[int(h * 0.9):] = False
ys, xs = np.nonzero(m); pts = list(zip(xs, ys)); clusters = []
for x, y in pts:
    for c in clusters:
        if abs(c[0] / c[2] - x) < 12 and abs(c[1] / c[2] - y) < 12: c[0] += x; c[1] += y; c[2] += 1; break
    else: clusters.append([x, y, 1])
for c in sorted(clusters, key=lambda c: -c[2]):
    if c[2] >= 15: print('%.3f %.3f %d' % (c[0] / c[2] / w, c[1] / c[2] / h, c[2]))
