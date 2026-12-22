"""Can the 40A tread hold without fishing line? no_line.py channel <A-E> <friction> | no_line.py holes <open share of the rim, 0 to 1>
Channels: deeper undercut grooves the rubber wraps into. Holes: rows of slots through the rim, idealised as rubber held rigidly at the inside of
the rim and carrying load over only that share of the circumference, so real holes would do worse. Unbonded, worst slice (cor1) and mean (cor0)."""
import sys; from tread_fea import *
RPM = [2000, 3000, 3500, 4000, 4500]; B = dict(RH=18.5, W=11.4, h=.4)
C = {'A': ('two 2.6/4.4 mm channels', dict(B, grooves=(3.1, 8.3), gd=2., w0=2.6, w1=4.4, nd=.8)),
     'B': ('two 3.2/4.6 mm channels', dict(B, grooves=(3.1, 8.3), gd=2., w0=3.2, w1=4.6, nd=.8)),
     'C': ('one 6/9 mm channel', dict(B, grooves=(5.7,), gd=2., w0=6., w1=9., nd=.8)),
     'D': ('three 1.8/3.0 mm channels', dict(B, grooves=(2.1, 5.7, 9.3), gd=2., w0=1.8, w1=3., nd=.8)),
     'E': ('two 2.6/4.4 mm channels, 2 mm tread', dict(B, RH=19., grooves=(3.1, 8.3), gd=2., w0=2.6, w1=4.4, nd=.8))}
if sys.argv[1] == 'channel':
    n, k = C[sys.argv[2]]; t = Tread(**k); t.fric = float(sys.argv[3])
    for c in (1, 0): show(f'{n}, friction {t.fric}, cor{c}', ramp(t, '40A', RPM, c))
else:
    f = float(sys.argv[2])
    for w, g in ((3., (2.7, 8.6)), (2.4, (1.8, 5.7, 9.6))):
        t = Tread(**B, grooves=g, gd=2.4, w0=w, w1=w+.001, nd=.4); t.fric, t.anchor, t.neckfrac = .5, True, f
        for c in (1, 0): show(f'{len(g)} rows of {w} mm slots, {f:.0%} open, cor{c}', ramp(t, '40A', RPM, c))
