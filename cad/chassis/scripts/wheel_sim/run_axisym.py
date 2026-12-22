"""usage: run_axisym.py <case>;  worst-case slices of the ring: Coriolis +1 (outboard), -1 (inboard), 0"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tread_fea import *
R = [1000, 1500, 2000, 2500, 3000, 3500, 4000, 4500, 5000]; CORD = (18.75, (1.5, 3.5, 6., 8.5, 10.5), 3000.)
NEW = dict(RH=18.5, W=11.4, nd=.45); CORD8 = (19.0, (.75, 2., 3.5, 5.25, 6.75, 8.5, 10., 10.9), 3000.)
C = {'40A+cord_new': ('40A', CORD8), '40A': ('40A', None), '50A': ('50A', None), '60A': ('60A', None), '40A+cord': ('40A', CORD), '50A+cord': ('50A', CORD)}
g, cord = C[sys.argv[1]]; t = Tread(h=float(sys.argv[2]), **NEW) if sys.argv[1] == '40A+cord_new' else Tread(h=float(sys.argv[2])); t.fric = float(sys.argv[3]) if len(sys.argv) > 3 else 0.
for b in ((False,) if t.fric or len(sys.argv) > 4 else (False, True)):
    for c in (1, 0, -1): show(f"{sys.argv[1]} {'bonded' if b else 'unbonded'} cor {c:+d} mu={t.fric}", ramp(t, g, R, c, b, cord))
