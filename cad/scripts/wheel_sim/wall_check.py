"""Find walls too thin to print: slice a STEP every 0.2 mm (z up, as printed) and list where a wall is narrower than <min mm>.
usage: wall_check.py <part.step> [min_wall=1.15]      (1.15 = 3 lines of a 0.4 mm nozzle, less rounding)
Needs cadquery, trimesh, shapely, networkx, rtree."""
import sys, numpy as np, trimesh, cadquery as cq
v, f = cq.importers.importStep(sys.argv[1]).val().tessellate(.02, .1); m = trimesh.Trimesh([p.toTuple() for p in v], f); t = float(sys.argv[2]) if len(sys.argv) > 2 else 1.15; hits = {}
for z in np.arange(m.bounds[0][2]+.1, m.bounds[1][2], .2):
    sec = m.section([0, 0, 1], [0, 0, z])
    if sec is None: continue
    path, T = sec.to_2D(to_2D=trimesh.transformations.translation_matrix([0, 0, -z]))
    for A in path.polygons_full:
        A = A.buffer(0); thin = A.difference(A.buffer(-t/2).buffer(t/2+.02))
        for g in getattr(thin, 'geoms', [thin]):
            if g.area < .1: continue                      # rounded corner crumbs
            c = g.representative_point(); r = round(np.hypot(c.x, c.y)); h = hits.setdefault(r, [set(), 9e9, -9e9, 9]); w = next((q for q in np.arange(.05, t, .05) if g.buffer(.02).intersection(A.buffer(-q/2).buffer(q/2+.02)).area < .5*g.area), t)
            h[0].add(round(np.degrees(np.arctan2(c.y, c.x))/10)*10); h[1] = min(h[1], z); h[2] = max(h[2], z); h[3] = min(h[3], w)
print(sys.argv[1].split('/')[-1], 'walls under %.2f mm:' % t if hits else 'has no wall under %.2f mm' % t)
for r, h in sorted(hits.items()): print('  r ~%d: down to about %.2f mm, z %.1f to %.1f, at %d angles %s' % (r, h[3], h[1], h[2], len(h[0]), sorted(h[0])[:6]))
