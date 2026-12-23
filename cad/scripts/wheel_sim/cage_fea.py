#!/usr/bin/env python3
"""Tread FEA for hubs made of plain rectangles in section: smooth floor, optional outboard flange, printed hoops and/or turns of line.
Same solver, loads and limits as tread_fea.py; only the mesh and the contact faces differ. Each hub face pushes back along its own normal, so sliding past a hoop's corner is not modelled.
usage: cage_fea.py <case> <mesh mm> <friction> [coriolis +1 0 -1 ...]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tread_fea import *
class Cage(Tread):
    def __init__(s, RH, W=11.4, solids=(), h=.45, edge=None):
        """solids: (r0, r1, z0, z1) hub rectangles that stick up through the rubber (hoops, flange). edge=(r, z): the outboard face slopes from W at r to z at the tread OD"""
        super().__init__(W=W, RH=RH, h=2.)                                   # for the element kernels; mesh and contact are replaced below
        def ax(lo, hi, cuts):
            b = sorted({lo, hi, *[round(c, 4) for c in cuts if lo < c < hi]})
            return np.concatenate([np.linspace(p, q, max(2, round((q-p)/h))+1)[:-1] for p, q in zip(b, b[1:])]+[[hi]])
        r = ax(RH, RT, [c for q in solids for c in q[:2]]); z = ax(0., W, [c for q in solids for c in q[2:]])
        hub = lambda a, b: a < RH or any(q[0] < a < q[1] and q[2] < b < q[3] for q in solids)
        ix = {}; P = []; Q = []; con = []
        def node(i, j):
            if (i, j) not in ix: ix[i, j] = len(P); P.append((r[i], z[j]))
            return ix[i, j]
        cr = np.r_[RH-.1, (r[1:]+r[:-1])/2]; cz = (z[1:]+z[:-1])/2
        for i in range(len(r)-1):
            for j in range(len(z)-1):
                a, b = cr[i+1], cz[j]
                if hub(a, b): continue
                n = [node(i, j), node(i, j+1), node(i+1, j+1), node(i+1, j)]; Q.append(n)
                if hub(cr[i], b): con.append((n[0], n[1], 1., 0., r[i]))                                     # hub below: rubber must stay above r
                if i+2 < len(cr) and hub(cr[i+2], b): con.append((n[3], n[2], -1., 0., -r[i+1]))             # hoop above
                if j > 0 and hub(a, cz[j-1]): con.append((n[0], n[3], 0., 1., z[j]))                         # hoop inboard
                if j+1 < len(cz) and hub(a, cz[j+1]): con.append((n[1], n[2], 0., -1., -z[j+1]))             # hoop or flange outboard
        P, Q = np.array(P), np.array(Q)
        s.face = P[:, 1] > W-1e-6                                            # outboard face
        if edge: P[:, 1] *= 1+(edge[1]/W-1)*np.clip((P[:, 0]-edge[0])/(RT-edge[0]), 0, 1)
        s.P2, s.Q2, s.n2, s.nn = P, Q, len(P), len(P); dth = np.radians(3); s.nodemap = lambda k: np.arange(len(P))
        s.E = np.hstack([Q, Q]); s.T = np.hstack([np.zeros(Q.shape), np.full(Q.shape, dth)]); s.RZ = np.tile(P[Q], (1, 2, 1))
        d = (3*s.E[:, :, None]+np.arange(3)).reshape(len(s.E), 24); s.d = d; s.I = np.repeat(d, 24, 1).ravel(); s.J = np.tile(d, (1, 24)).ravel()
        s.cnod = np.array([c[:2] for c in con]); nrm = np.array([c[2:4] for c in con]); off = np.array([c[4] for c in con]); s.in2 = s.innodes = np.unique(s.cnod); L = np.linalg.norm(P[s.cnod[:, 0]]-P[s.cnod[:, 1]], axis=1)
        s.cargs = (P[s.cnod], nrm, off, L); s.fl = np.zeros((len(con), 3)); s.cd = np.stack([3*s.cnod[:, 0], 3*s.cnod[:, 0]+2, 3*s.cnod[:, 1], 3*s.cnod[:, 1]+2], 1); s.Pall = P
        gx, gw = np.polynomial.legendre.leggauss(3); gx = (gx+1)/2; gw = gw/2; EPS = .008
        def gap(v, Pm, n, o, x): return o-((1-x)*(Pm[0]+v[0])+x*(Pm[1]+v[1])) @ n
        def pot(v, Pm, n, o, L, fl):
            v = v.reshape(2, 2); e = 0.
            for m, (x, wg) in enumerate(zip(gx, gw)):
                dv = (1-x)*v[0]+x*v[1]; sl = dv @ jnp.array([-n[1], n[0]])
                e = e+wg*L*(EPS*jax.nn.softplus((gap(v, Pm, n, o, x)-.01)/EPS))**2/2+wg*L*fl[m]*(jnp.sqrt(sl**2+.01**2)-.01)
            return e
        def pen(v, Pm, n, o, L): v = v.reshape(2, 2); return jnp.stack([EPS*jax.nn.softplus((gap(v, Pm, n, o, x)-.01)/EPS) for x in gx])
        s.pen = jax.jit(jax.vmap(pen)); s.cg = jax.jit(jax.vmap(jax.grad(pot))); s.cH = jax.jit(jax.vmap(jax.hessian(pot))); s.cp = jax.jit(jax.vmap(pot))
    def report(s, u, grade):
        o = super().report(u, grade); U = u.reshape(-1, 3)[:, [0, 2]]; r, z = (s.P2+U)[s.face].T; o['out'] = U[s.face, 1].max()
        y2 = np.maximum(r**2-13.5**2, 0); o['lip'] = (np.sqrt(LIP_R**2-y2)-51.45-z)[r > 13.6].min(); o['wall'] = (64.05-51.45-z).min(); return o
LIP_R = 64.6                                                 # inner radius of the 1 mm frame lip at the top and bottom of each wheel well, 13.5 mm and more from the axle
FL = lambda r, z0=10.4: (0, r, z0, 12.)                     # outboard flange
HP = lambda z0, w=1.4, r0=17.6, r1=19.: (r0, r1, z0, z0+w)   # hoop
CASES = {                                                    # hub, line (radius, z of each turn, EA)
 'new':       (dict(RH=16.2, W=11., edge=(19., 10.3), solids=[FL(19.), HP(1.), HP(4.1), HP(7.3)]), None),   # the current wheel (R_H, HP_*, FL_* and Z_EDGE in wheel_v33.py)
 'two_hoops': (dict(RH=16.2, solids=[FL(19.), HP(1.6, 1.6), HP(6., 1.6)]), None),
 'no_flange': (dict(RH=16.2, solids=[HP(1.), HP(5.), HP(9.)]), None),
 'flange':    (dict(RH=17., solids=[FL(19.)]), None),
 'line':      (dict(RH=17., solids=[FL(19.)]), (18.8, (1.2, 3.4, 5.6, 7.8, 9.8), 3000.)),
}
if __name__ == '__main__':
    kw, cord = CASES[sys.argv[1]]; t = Cage(h=float(sys.argv[2]), **kw); t.fric = float(sys.argv[3])
    for c in map(float, sys.argv[4:] or (1, 0, -1)):
        o = ramp(t, '40A', [2000, 3000, 3500, 4000, 4500, 5000], c, False, cord); show(f'{sys.argv[1]} cor {c:+.0f} mu={t.fric}', o)
        print('   gap left to the frame lip / end wall:', '  '.join(f"{r}: {v[0]['lip']:.2f} / {v[0]['wall']:.2f}" for r, v in o.items() if v), flush=True)
