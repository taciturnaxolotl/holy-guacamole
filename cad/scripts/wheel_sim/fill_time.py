#!/usr/bin/env python3
"""How long the two-wheel mould takes to fill from its basin: rubber creeps through each gate, then both ways round the ring to meet on the far side.
Thin-gap flow: the resistance of the gap's real section (hoops, posts, flange, and the wider collar above the fill line) at each height, driven by the slope of the rubber's surface. Constant viscosity, no surface tension.
usage: fill_time.py [viscosity Pa.s ...]   (VytaFlex 40 is 2.0 when just mixed)"""
import sys, numpy as np
from scipy.sparse import lil_matrix; from scipy.sparse.linalg import spsolve
RHO, G, D = 1030., 9.81, .1                                              # D: grid across the section, mm
R, Z = np.meshgrid(np.arange(16.2+D/2, 23, D), np.arange(D/2, 18, D), indexing='ij')      # Z up from the tread's outboard edge; 11 = fill line, 18 = top of the collar
def section(level, post):
    s = (Z < level) & (R < np.where(Z < 11, 21, np.minimum(21+Z-11, 23))) & ~((Z < .6) & (R < 19))
    for a in (1., 4.1, 7.3): s &= ~((R > 17.6) & (R < 19) & (11-Z > a) & (11-Z < a+1.4))
    return s & ~((R < 18.3) & (Z < 11)) if post else s
def conductance(level, post):
    """m^4: flow = conductance * pressure gradient / viscosity"""
    s = section(level, post); n = s.sum()
    if n < 3: return 1e-20
    ix = -np.ones(s.shape, int); ix[s] = range(n); A = lil_matrix((n, n))
    for i, j in zip(*np.where(s)):
        for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            a, c = i+di, j+dj; k = ix[i, j]
            if 0 <= a < s.shape[0] and 0 <= c < s.shape[1] and s[a, c]: A[k, k] += 1; A[k, ix[a, c]] -= 1
            elif not (dj == 1 and Z[i, j]+D >= level): A[k, k] += 2     # wall; the rubber's own surface is free
    return spsolve(A.tocsr(), np.full(n, D*D)).sum()*D*D*1e-12
LV = np.r_[np.linspace(.2, 11, 16), 12, 13.5, 15.5, 18]; POST = 2/5.65    # share of the way round that is post
CON = np.array([1/((1-POST)/conductance(l, 0)+POST/conductance(l, 1)) for l in LV])
VOL = np.array([(1-POST)*section(l, 0).sum()+POST*section(l, 1).sum() for l in LV])*D*D*1e-6      # m2 of rubber in the section at each height
N = 60; DX = np.pi*.0185/N
def run(mu, tpour=20., pour=11.7e-6, gate_w=.010, gate_h=.0025, gate_l=.008, brim=.034):
    """gate_w x gate_h: the rectangle that flows like the drawn gate (8 wide, sloped roof). Returns when the far side reaches 9 and 10.8 mm, and how far the near side gets above the fill line"""
    a = np.zeros(N); hb = t = put = top = 0.; out = {}; cg = gate_w*gate_h**3/12*(1-.63*gate_h/gate_w); dt = .003*mu
    while t < 3600 and len(out) < 2:
        h = np.interp(a, np.r_[0, VOL], np.r_[0, LV])/1e3; q = RHO*G/mu*np.interp(np.maximum(h[1:], h[:-1])*1e3, np.r_[0, LV], np.r_[0, CON])*(h[:-1]-h[1:])/DX
        A = 1.6e-4 if hb < .0193 else 4.0e-4; qg = np.clip(RHO*G/mu*cg*(hb-h[0])/gate_l*min(1, max(hb, h[0])/gate_h)**3/2, -1e-6, min(1e-6, hb*A/dt/4))    # to one side of one wheel
        d = np.zeros(N); d[:-1] -= q; d[1:] += q; d[0] += qg; a += d*dt/DX
        add = min(pour/tpour*dt, pour-put) if hb < brim else 0.; put += add; hb += (add-4*qg*dt)/A; t += dt; top = max(top, h[0]*1e3-11)
        for z in (9, 10.8):
            if h[-1] > z/1e3: out.setdefault(z, round(t))
    return out, top
if __name__ == '__main__':
    for name, gh in (('gate as drawn', .0025), ('a gate twice as deep', .0045)):
        for mu in map(float, sys.argv[1:] or (2, 4, 10)): o, top = run(mu, gate_h=gh); print(f'{name}, {mu:g} Pa.s:', 'overflows the collar' if top > 6.9 else f'far side at 9 / 10.8 of 11 mm after {o[9]} / {o[10.8]} s; near side peaks {top:.1f} mm over the fill line (collar 7)')
