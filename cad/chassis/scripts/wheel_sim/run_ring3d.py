"""full-ring check (Coriolis really does reverse round the wheel): run_ring3d.py <grade> <bonded 0/1> <cord 0/1, 2 = the current wheel: 2.5 x 11.4 tread, 8 turns> rpm..."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tread_fea import *; import time
t0 = time.time(); g, b, c = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); t = Tread(h=.75, nth=24, RH=18.5, W=11.4, nd=.45) if c == 2 else Tread(h=.75, nth=24)
o = ramp(t, g, [float(q) for q in sys.argv[4:]], 1, bool(b), ((19.0, (.75, 2., 3.5, 5.25, 6.75, 8.5, 10., 10.9), 3000.) if c == 2 else (18.6, (1.5, 3.5, 6., 8.5, 10.5), 3000.)) if c else None)
show(f'3D ring {g} bonded={b} cord={c}', o); print('nodes', t.nn, 'time %.0f' % (time.time()-t0))
