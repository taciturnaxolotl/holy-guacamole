#!/usr/bin/env python3
"""Tread held by keyhole grooves across the hub's rim (narrow at the surface, round underneath), seen end-on: plane strain, half of one groove pitch, rigid hub.
Same rubber, wheel speed and frictionless unbonded contact as tread_fea.py. Only the wheel's own spin loads it: the V along the axle and the axial loads are not modelled, so real limits are lower.
usage: groove_fea.py <hub radius> <grooves> <mouth mm> <bulb dia mm> <mesh mm> [bulb centre depth]"""
import sys, numpy as np, jax, jax.numpy as jnp, scipy.sparse as sp, gmsh
from scipy.sparse.linalg import splu
jax.config.update('jax_enable_x64', True)
MU = .69/1.75; RHO = 1.03e-9; RC = 57.45; RT = 21.0; LIP = .15                      # as tread_fea.py; LIP rounds the groove's mouth
class Groove:
    def __init__(s, RH, n, mouth, bulb, h, dep=None):
        s.RH, s.half, s.m, s.R = RH, np.pi/n, mouth/2, bulb/2; dep = dep or mouth*.45+bulb/2; s.yc = RH-dep
        gmsh.initialize(); gmsh.option.setNumber('General.Terminal', 0); o = gmsh.model.occ; a = s.half
        ring = o.cut([(2, o.addDisk(0, 0, 0, RT, RT))], [(2, o.addDisk(0, 0, 0, RH, RH))])[0]
        key = o.fuse([(2, o.addRectangle(-s.m, s.yc, 0, 2*s.m, dep+.3))], [(2, o.addDisk(0, s.yc, 0, s.R, s.R))])[0]
        allr = o.fuse(ring, key)[0]; c, d = np.sin(a)*40, np.cos(a)*40
        p = [o.addPoint(0, 0, 0), o.addPoint(0, 40, 0), o.addPoint(c, d, 0)]; w = o.addPlaneSurface([o.addCurveLoop([o.addLine(p[0], p[1]), o.addLine(p[1], p[2]), o.addLine(p[2], p[0])])])
        o.intersect(allr, [(2, w)]); o.synchronize()
        gmsh.option.setNumber('Mesh.MeshSizeMax', h); gmsh.option.setNumber('Mesh.MeshSizeMin', h); gmsh.option.setNumber('Mesh.RecombineAll', 1); gmsh.option.setNumber('Mesh.SubdivisionAlgorithm', 1); gmsh.option.setNumber('Mesh.Algorithm', 8); gmsh.model.mesh.generate(2)
        t, x, _ = gmsh.model.mesh.getNodes(); ix = {k: i for i, k in enumerate(t)}; P = x.reshape(-1, 3)[:, :2]
        Q = np.array([ix[k] for k in gmsh.model.mesh.getElementsByType(3)[1]]).reshape(-1, 4); used = np.unique(Q); re = -np.ones(len(P), int); re[used] = range(len(used)); P, Q = P[used], re[Q]; gmsh.finalize()
        cr = lambda u, v: u[:, 0]*v[:, 1]-u[:, 1]*v[:, 0]; neg = cr(P[Q[:, 1]]-P[Q[:, 0]], P[Q[:, 2]]-P[Q[:, 0]]) < 0; Q[neg] = Q[neg][:, ::-1]
        s.P, s.Q = P, Q; r = np.hypot(*P.T); s.d = (2*Q[:, :, None]+np.arange(2)).reshape(-1, 8)
        e = np.sort(np.vstack([Q[:, [i, (i+1) % 4]] for i in range(4)]), 1); u, cnt = np.unique(e, axis=0, return_counts=True); b = u[cnt == 1]; mid = P[b].mean(1); ang = np.arctan2(mid[:, 0], mid[:, 1])
        s.ce = b[(np.abs(mid[:, 0]) > 1e-4) & (np.abs(ang-a) > 1e-4) & (np.hypot(*mid.T) < RT-.05)]; s.L = np.linalg.norm(P[s.ce[:, 0]]-P[s.ce[:, 1]], axis=1); s.cd = (2*s.ce[:, :, None]+np.arange(2)).reshape(-1, 4)
        # symmetry: groove centre slides on x=0, mid-land on its own radius (rotated dofs)
        nn = len(P); T = sp.lil_matrix((2*nn, 2*nn)); fr = np.ones(2*nn, bool); an = np.arctan2(P[:, 0], P[:, 1]); 
        for i in range(nn):
            q = a if abs(an[i]-a) < 1e-6 else 0.; ca, sa = np.cos(q), np.sin(q); T[2*i, 2*i] = ca; T[2*i, 2*i+1] = sa; T[2*i+1, 2*i] = -sa; T[2*i+1, 2*i+1] = ca
            if q or abs(P[i, 0]) < 1e-7: fr[2*i] = False
        s.T = T.tocsc()[:, fr]
        g = 1/np.sqrt(3); xi = np.array([(-1, -1), (1, -1), (1, 1), (-1, 1)]); gp = xi*g; N = jnp.array([[(1+q[0]*c[0])*(1+q[1]*c[1])/4 for c in xi] for q in gp]); dN = jnp.array([[[c[0]*(1+q[1]*c[1])/4 for c in xi], [c[1]*(1+q[0]*c[0])/4 for c in xi]] for q in gp])
        def en(u, X, w):
            x = X+u.reshape(4, 2); Jx = dN @ X; dA = jnp.linalg.det(Jx); G = jnp.linalg.solve(Jx, dN); F = jnp.einsum('gja,ai->gij', G, x); J = jnp.linalg.det(F); A = dA.sum(); Th = (J*dA).sum()/A
            W = (MU/2*(jnp.abs(J)**(-2/3)*(jnp.sum(F*F, (1, 2))+1)-3)*dA).sum()+150*MU/2*(Th-1)**2*A
            return jnp.where(J.min() > 0, W-RHO*w**2/2*(jnp.sum((N @ x)**2, 1)*dA).sum(), jnp.inf)
        def sd(p):                                             # > 0 inside the hub: distance to the space the rubber may fill, corners rounded by LIP
            x, y = jnp.abs(p[0]), p[1]; f = jnp.array([RH-jnp.sqrt(x*x+y*y), jnp.maximum(x-s.m, s.yc-y), jnp.sqrt(x*x+(y-s.yc)**2+1e-12)-s.R]); k = LIP*.35
            return -k*jax.nn.logsumexp(-f/k)
        gx, gw = np.polynomial.legendre.leggauss(3); gx = (gx+1)/2; gw = gw/2; EPS = .008
        def con(v, X, L): x = X+v.reshape(2, 2); return sum(q*L*(EPS*jax.nn.softplus((sd((1-t)*x[0]+t*x[1])-.01)/EPS))**2/2 for t, q in zip(gx, gw))
        s.f = [jax.jit(jax.vmap(m(en), (0, 0, None))) for m in (lambda f: f, jax.grad, jax.hessian)]; s.c = [jax.jit(jax.vmap(m(con))) for m in (lambda f: f, jax.grad, jax.hessian)]; s.sd = jax.jit(jax.vmap(sd))
    def solve(s, u, rpm):
        w = rpm*np.pi/30*RC/RT; kp = 80*MU; X = s.P[s.Q]; XC = s.P[s.ce]; n = len(u)
        E = lambda v: float(s.f[0](v[s.d], X, w).sum()+kp*s.c[0](v[s.cd], XC, s.L).sum())
        e0 = E(u)
        for it in range(120):
            g = np.bincount(s.d.ravel(), np.asarray(s.f[1](u[s.d], X, w)).ravel(), n); np.add.at(g, s.cd, kp*np.asarray(s.c[1](u[s.cd], XC, s.L)))
            H = np.asarray(s.f[2](u[s.d], X, w)); C = kp*np.asarray(s.c[2](u[s.cd], XC, s.L))
            K = sp.csc_matrix((np.r_[H.ravel(), C.ravel()], (np.r_[np.repeat(s.d, 8, 1).ravel(), np.repeat(s.cd, 4, 1).ravel()], np.r_[np.tile(s.d, (1, 8)).ravel(), np.tile(s.cd, (1, 4)).ravel()])), (n, n)); K = (s.T.T @ K @ s.T).tocsc(); gf = s.T.T @ g; lam = 0.; I = sp.eye(len(gf), format='csc')
            while True:
                dx = splu(K+lam*I).solve(-gf)
                if gf @ dx < 0 and np.abs(dx).max() < 3: break
                lam = max(4*lam, 1e-3*np.median(K.diagonal()))
            m = np.abs(dx).max(); t = min(1., .3/m); st = s.T @ dx; sl = gf @ dx
            while t > 1e-6:
                e1 = E(u+t*st)
                if np.isfinite(e1) and e1 <= e0+1e-4*t*sl+1e-14: break
                t /= 2
            else: return u, m < 1e-2
            u = u+t*st; e0 = e1
            if np.abs(u).max() > 4: return u, False
            if m < 1e-4: return u, True
        return u, False
    def report(s, u):
        U = u.reshape(-1, 2); r0 = np.hypot(*s.P.T); r1 = np.hypot(*(s.P+U).T); od = r0 > RT-1e-3; land = np.abs(r0-s.RH) < 1e-3
        X, x = s.P[s.Q], (s.P+U)[s.Q]; d = np.array([[-1, 1, 1, -1], [-1, -1, 1, 1]])/4; F = np.einsum('eja,eai->eij', np.linalg.solve(d @ X, np.broadcast_to(d, (len(X), 2, 4))), x); lam = np.linalg.svd(F, compute_uv=False)[:, 0]
        return dict(grow=(r1-r0)[od].max(), lift=(r1-r0)[land].max(), stretch=lam.max(), pull=U[r0 < s.yc][:, 1].max())
if __name__ == '__main__':
    a = list(map(float, sys.argv[1:])); t = Groove(a[0], int(a[1]), *a[2:]); u = np.zeros(2*len(t.P)); print(sys.argv[1:], len(t.Q), 'quads')
    for rpm in range(1000, 5001, 250):
        u, ok = t.solve(u, rpm)
        if not ok: print(f'{rpm:5d} rpm  LETS GO'); break
        if rpm % 500 == 0 or 1: print(f'{rpm:5d} rpm ', '  '.join(f'{k} {v:.2f}' for k, v in t.report(u).items()), flush=True)
