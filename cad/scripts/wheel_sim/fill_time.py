#!/usr/bin/env python3
"""How long the two-wheel mould takes to fill from its basin: rubber creeps through each gate, then both ways round the ring to meet on the far side.
Thin-gap flow: the resistance of the gap's real section (hoops, posts, flange, and the lid once it is full) at each height, driven by the slope of the rubber's surface. Constant viscosity, no surface tension.
usage: fill_time.py [viscosity Pa.s ...]   (VytaFlex 40 is 2.0 when just mixed)"""
import sys, numpy as np
from scipy.sparse import lil_matrix; from scipy.sparse.linalg import spsolve
RHO, G, D = 1030., 9.81, .1                                              # D: grid across the section, mm
R, Z = np.meshgrid(np.arange(16.2+D/2, 21, D), np.arange(D/2, 11, D), indexing='ij')      # Z up from the tread's outboard edge; 11 = the lid
def section(level, post):
    s = (Z < level) & (R < 21) & ~((Z < .6) & (R < 19))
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
            elif not (dj == 1 and Z[i, j]+D >= level and level < 11): A[k, k] += 2     # wall or lid; the rubber's own surface is free
    return spsolve(A.tocsr(), np.full(n, D*D)).sum()*D*D*1e-12
LV = np.r_[np.linspace(.2, 10.9, 16), 11]; POST = 2/5.65                  # share of the way round that is post
CON = np.array([1/((1-POST)/conductance(l, 0)+POST/conductance(l, 1)) for l in LV])
VOL = np.array([(1-POST)*section(l, 0).sum()+POST*section(l, 1).sum() for l in LV])*D*D*1e-6      # m2 of rubber in the section at each height
LV, VOL, CON = np.r_[0, LV, 60], np.r_[0, VOL, VOL[-1]+49e-3*2e-4], np.r_[0, CON, CON[-1]]       # above 11 the height is pressure under the lid. The 0.2 mm wide standpipe is only there to keep the sum stable
BZ, BV = np.array([0, 9, 13, 21, 31.8, 35.3, 40])/1e3, np.array([0, 1.72, 2.36, 6.13, 14.21, 16.88, 20.5])*1e-6    # basin: height above its floor, volume with both gates (from the CAD)
GAP, GAP_L = .25e-3, 2.1e-3                                              # the air gap round the lid: rubber that follows the air out ends up in the gutter
N = 40; DX = np.pi*.0185/N
def run(mu, pour, tpour=20., gate_w=.010, gate_h=.0025, gate_l=.008, end=7200.):
    """gate_w x gate_h: the rectangle that flows like the drawn gate (8 wide, sloped roof). Returns when the far side reaches 9 and 10.9 mm, what has leaked into both gutters by then, and the basin's highest level"""
    a = np.zeros(N); vb = t = leak = hi = 0.; out = {}; cg = gate_w*gate_h**3/12*(1-.63*gate_h/gate_w); dt = 2.5e-4*mu
    while t < end and len(out) < 2:
        h = np.interp(a, VOL, LV)/1e3; hb = np.interp(vb, BV, BZ); hi = max(hi, hb)
        q = RHO*G/mu*np.interp(np.maximum(h[1:], h[:-1])*1e3, LV, CON)*(h[:-1]-h[1:])/DX
        qg = np.clip(RHO*G/mu*cg*(hb-h[0])/gate_l*min(1, max(hb, h[0])/gate_h)**3/2, -1e-6, min(1e-6, vb/dt/8))    # to one side of one wheel
        lk = GAP**3/12/mu*RHO*G*np.maximum(h-11e-3, 0)/GAP_L*DX*21/18.5
        d = -lk; d[:-1] -= q; d[1:] += q; d[0] += qg; a += d*dt/DX; leak += 4*lk.sum()*dt
        vb += (pour/tpour if t < tpour else 0)*dt-4*qg*dt; t += dt
        for z in (9, 10.9):
            if h[-1] > z/1e3: out.setdefault(z, round(t))
    return out, leak*1e6, hi*1e3
if __name__ == '__main__':
    for pour in (14.2, 18.):
        for mu in map(float, sys.argv[1:] or (2, 4, 10)):
            o, lk, hi = run(mu, pour*1e-6); print(f'{pour:g} mL, {mu:g} Pa.s: far side at 9 / 10.9 of 11 mm after {o.get(9)} / {o.get(10.9)} s; {lk:.2f} mL past the lids by then; basin peaks {hi:.0f} mm up (rim 35.3)', flush=True)
