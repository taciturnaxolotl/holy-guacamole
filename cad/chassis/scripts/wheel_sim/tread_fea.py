#!/usr/bin/env python3
"""Large-strain FEA of the cast tread on a rigid hub (neo-Hookean Q1P0 hex, unilateral penalty contact on the hub profile).
Local axes match wheel_v33.py: axle = z, z=0 at the motor can, z=W outboard. Units mm, N, MPa, tonne, s.
Loads: wheel's own spin, chassis spin (axial), Coriolis (axial, reverses twice per wheel turn), at no-slip wheel speed.
Ribs are left out (they carry torque, not radial load). Contact is frictionless when unbonded (pessimistic); bonded = perfect bond (optimistic)."""
import numpy as np, jax, jax.numpy as jnp, scipy.sparse as sp
from functools import partial
from pypardiso import PyPardisoSolver
jax.config.update('jax_enable_x64', True)
MU = {'40A': .69/1.75, '50A': 1.482/1.75, '60A': 2.068/1.75}      # from Smooth-On 100% modulus: s_eng = mu(2-1/4)
RHO = 1.03e-9; X0 = 51.5; RC = 57.45; RT = 21.0
class Tread:
    def __init__(s, W=12., grooves=(4., 8.), RH=18., gd=1.2, w0=2.0, w1=3.4, nd=0., h=.5, nth=1, dth=np.radians(3)):
        """nth=1: one axisymmetric slice. nth>1: full ring."""
        s.W, s.RH, s.gd, s.w0, s.w1, s.gr = W, RH, gd, w0, w1, grooves
        br = sorted({0., W, *[g-w0/2 for g in grooves], *[g+w0/2 for g in grooves]})
        z = np.concatenate([np.linspace(a, b, max(2, round((b-a)/h))+1)[:-1] for a, b in zip(br, br[1:])]+[[W]])
        nr = max(3, round((RT-RH)/h)); r = np.linspace(RH, RT, nr+1); P = []; Q = []; ix = {}
        def node(a, b):
            k = (round(a, 5), round(b, 5))
            if k not in ix: ix[k] = len(P); P.append((a, b))
            return ix[k]
        for i in range(nr):
            for j in range(len(z)-1): Q.append([node(r[i], z[j]), node(r[i+1], z[j]), node(r[i+1], z[j+1]), node(r[i], z[j+1])])
        HW = lambda r: w0/2+(w1-w0)/2*np.maximum(RH-nd-r, 0)/(gd-nd)      # groove half-width: straight lip nd deep, then the dovetail
        rg = np.concatenate([np.linspace(RH-gd, RH-nd, max(2, round((gd-nd)/h))+1), np.linspace(RH-nd, RH, max(1, round(nd/h))+1)[1:] if nd else []]); ng = len(rg)-1
        for g in grooves:
            zz = z[(z > g-w0/2-1e-6) & (z < g+w0/2+1e-6)]
            f = lambda i, zj: (rg[i], g+(zj-g)*HW(rg[i])/(w0/2))
            for i in range(ng):
                for j in range(len(zz)-1): Q.append([node(*f(i, zz[j])), node(*f(i+1, zz[j])), node(*f(i+1, zz[j+1])), node(*f(i, zz[j+1]))])
        P = np.array(P); Q = np.array(Q)[:, [0, 3, 2, 1]]; n2 = len(P); s.P2, s.Q2, s.n2, s.nth = P, Q, n2, nth
        if nth == 1:
            th = np.array([0, dth]); s.nn = n2; s.nodemap = lambda k: np.arange(n2); s.frac = dth/(2*np.pi)
        else:
            th = np.linspace(0, 2*np.pi, nth+1); s.nn = n2*nth; s.nodemap = lambda k: np.arange(n2)+n2*(k % nth); s.frac = 1.
        E = []; T = []
        for k in range(len(th)-1):
            a, b = s.nodemap(k), s.nodemap(k+1); E.append(np.hstack([a[Q], b[Q]])); T.append(np.hstack([np.full(Q.shape, th[k]), np.full(Q.shape, th[k+1])]))
        s.E, s.T = np.vstack(E), np.vstack(T); s.RZ = np.tile(P[Q], (len(th)-1, 2, 1))
        rad = P[:, 0]; hubn = (np.abs(rad-RH) < 1e-6) | (rad < RH)
        inner = np.zeros(n2, bool)                       # nodes on the hub surface: lands, flanks and groove floors
        for i, (a, b) in enumerate(P):
            if abs(a-RH) < 1e-6 and not any(g-w0/2+1e-6 < b < g+w0/2-1e-6 for g in grooves): inner[i] = True
            if a < RH-1e-6:
                g = min(grooves, key=lambda q: abs(q-b)); hw = HW(a)
                if a < RH-gd+1e-6 or abs(abs(b-g)-hw) < 1e-6: inner[i] = True
        s.in2 = np.where(inner)[0]; s.th = th[:max(1, nth)] if nth > 1 else np.array([0.])
        s.free_t = nth > 1
        s.dV2 = None
        g = 1/np.sqrt(3); gp = np.array([(a, b, c) for a in (-g, g) for b in (-g, g) for c in (-g, g)])
        c = np.array([(-1, -1), (1, -1), (1, 1), (-1, 1)]); s.xi = np.vstack([np.hstack([c, -np.ones((4, 1))]), np.hstack([c, np.ones((4, 1))])])
        s.N = np.array([np.prod(1+s.xi*q, 1)/8 for q in gp])
        s.dN = np.array([[np.prod([1+s.xi[:, m]*q[m] if m != d else s.xi[:, d] for m in range(3)], 0)/8 for d in range(3)] for q in gp])  # gp,3,8
        s.solver = PyPardisoSolver(mtype=11)
        d = (3*s.E[:, :, None]+np.arange(3)).reshape(len(s.E), 24); s.d = d; s.I = np.repeat(d, 24, 1).ravel(); s.J = np.tile(d, (1, 24)).ravel()
        kw = dict(N=jnp.array(s.N), dN=jnp.array(s.dN))
        def energy(u, RZ, T, mu, w, cor, wb):
            u = u.reshape(8, 3); R, Z = RZ[:, 0], RZ[:, 1]; ct, st = jnp.cos(T), jnp.sin(T)
            X = jnp.stack([R*ct, R*st, Z], 1); ur, ut = R+u[:, 0], u[:, 1]
            x = jnp.stack([ur*ct-ut*st, ur*st+ut*ct, Z+u[:, 2]], 1)
            Jx = kw['dN'] @ X; dV = jnp.linalg.det(Jx); G = jnp.linalg.solve(Jx, kw['dN'])      # gp,3,8
            F = jnp.einsum('gja,ai->gij', G, x); J = jnp.linalg.det(F); V = dV.sum(); Th = (J*dV).sum()/V
            I1 = jnp.sum(F*F, (1, 2)); We = (mu/2*(jnp.abs(J)**(-2/3)*I1-3)*dV).sum()+150*mu/2*(Th-1)**2*V
            xg = kw['N'] @ x; Xg = kw['N'] @ X; uz = xg[:, 2]-Xg[:, 2]
            full = 1. if s.free_t else 0.
            Wl = RHO*(w**2/2*(xg[:, 0]**2+xg[:, 1]**2) + wb**2/2*((X0+xg[:, 2])**2+full*xg[:, 1]**2) + cor*2*w*wb*Xg[:, 0]*uz)
            return jnp.where(jnp.min(J) > 0, We-(Wl*dV).sum(), jnp.inf)
        s.g = jax.jit(jax.vmap(jax.grad(energy), (0, 0, 0, 0, None, None, None))); s.H = jax.jit(jax.vmap(jax.hessian(energy), (0, 0, 0, 0, None, None, None)))
        s.en = jax.jit(jax.vmap(energy, (0, 0, 0, 0, None, None, None)))
        # contact is sampled at 3 Gauss points on each tread edge that touches the hub, tagged by the hub face it was cast on
        gx, gw = np.polynomial.legendre.leggauss(3); gx = (gx+1)/2; gw = gw/2; con = []
        isin = set(s.in2.tolist())
        for q in Q:
            for a, b in ((0, 1), (1, 2), (2, 3), (3, 0)):
                m, n = q[a], q[b]
                if m not in isin or n not in isin: continue
                (r0, z0), (r1, z1) = P[m], P[n]
                if abs(r0-RH) < 1e-6 and abs(r1-RH) < 1e-6: con.append((m, n, 0, 0., np.hypot(r1-r0, z1-z0))) if not any(g-w0/2 < (z0+z1)/2 < g+w0/2 for g in grooves) else None
                elif abs(r0-r1) < 1e-6: con.append((m, n, 1, min(grooves, key=lambda g: abs(g-z0)), abs(z1-z0))) if abs(r0-(RH-gd)) < 1e-6 else None
                else:
                    g = min(grooves, key=lambda q: abs(q-(z0+z1)/2)); hw = HW
                    if abs(abs(z0-g)-hw(r0)) < 1e-5 and abs(abs(z1-g)-hw(r1)) < 1e-5: con.append((m, n, 2, g+(1e-3 if z0+z1 > 2*g else -1e-3), np.hypot(r1-r0, z1-z0)))
        s.cm = np.array([(c[0], c[1]) for c in con]); s.ck = np.array([c[2] for c in con]); s.cgv = np.array([c[3] for c in con]); s.cl = np.array([c[4] for c in con])
        LIP = .1                                          # the hub's lip edge is rounded by about 0.1 mm (MJF never prints it sharp)
        def pot(v, Pm, kind, gv, L, fl):                      # v = 2 nodes x (ur, uz)
            v = v.reshape(2, 2); e = 0.
            for m, (x, wg) in enumerate(zip(gx, gw)):
                q = (1-x)*(Pm[0]+v[0])+x*(Pm[1]+v[1]); a, b = q[0], q[1]
                g0 = jnp.round(gv*100)/100; sg = jnp.sign(gv-g0); k = (w1-w0)/2/(gd-nd); nx = 1/np.sqrt(1+k*k)
                hw = w0/2+k*.03*jax.nn.softplus((RH-nd-a)/.03)+LIP*jnp.exp(jnp.minimum((a-RH)/(LIP*.6), 20.))
                d = jnp.where(kind == 0, RH-a, jnp.where(kind == 1, RH-gd-a, (sg*(b-g0)-hw)*nx))
                EPS = .008; e = e+wg*L*(EPS*jax.nn.softplus((d-.01)/EPS))**2/2   # smoothed contact, ~0.01 mm
                dv = q-((1-x)*Pm[0]+x*Pm[1]); sl = jnp.where(kind == 2, (dv[0]-k*sg*dv[1])*nx, dv[1]); e = e+wg*L*fl[m]*(jnp.sqrt(sl**2+.01**2)-.01)   # Coulomb friction, lagged normal force
            return e
        def pen(v, Pm, kind, gv, L):                      # contact pressure / kp at the Gauss points
            v = v.reshape(2, 2); o = []
            for x in gx:
                a, b = (1-x)*(Pm[0]+v[0])+x*(Pm[1]+v[1]); g0 = jnp.round(gv*100)/100; sg = jnp.sign(gv-g0); k = (w1-w0)/2/(gd-nd)
                hw = w0/2+k*.03*jax.nn.softplus((RH-nd-a)/.03)+LIP*jnp.exp(jnp.minimum((a-RH)/(LIP*.6), 20.))
                d = jnp.where(kind == 0, RH-a, jnp.where(kind == 1, RH-gd-a, (sg*(b-g0)-hw)/np.sqrt(1+k*k))); o.append(.008*jax.nn.softplus((d-.01)/.008))
            return jnp.stack(o)
        s.pen = jax.jit(jax.vmap(pen)); s.fric = 0.
        s.anchor, s.neckfrac = False, 1.                      # through-hole study: fix the rubber at the groove floor; share of the rim that is hole
        s.cg = jax.jit(jax.vmap(jax.grad(pot))); s.cH = jax.jit(jax.vmap(jax.hessian(pot))); s.cp = jax.jit(jax.vmap(pot))
        s.innodes = np.concatenate([s.in2+n2*k for k in range(len(s.th))])
        nk = len(s.th); s.cnod = np.concatenate([s.cm+n2*k for k in range(nk)]); s.cargs = (np.tile(P[s.cm], (nk, 1, 1)), np.tile(s.ck, nk), np.tile(s.cgv, nk), np.tile(s.cl, nk))
        s.fl = np.zeros((len(s.cnod), 3)); s.cd = np.stack([3*s.cnod[:, 0], 3*s.cnod[:, 0]+2, 3*s.cnod[:, 1], 3*s.cnod[:, 1]+2], 1)
        s.Pall = np.tile(P, (len(s.th), 1))
    def solve(s, u, *a, **k):
        s.fl = 0*s.fl
        if not s.fric: return s._solve(u, *a, **k)
        for n in range(8):                               # fixed-point on the friction forces
            s.fl = .5*s.fl+.5*s.fric*np.asarray(s.pen(u[s.cd], *s.cargs))
            u1, ok = s._solve(u, *a, **k)
            if not ok: return u1, ok
            d = np.abs(u1-u).max(); u = u1
            if d < 3e-3 and n > 2: break
        return u, True
    def _solve(s, u, grade, rpm, cor=0., bonded=False, cord=None, maxit=70, verbose=False):
        """cord=(radius, z positions, EA): inextensible-ish hoop turns moulded into the tread."""
        mu = MU[grade] if isinstance(grade, str) else grade; wb = rpm*np.pi/30; w = wb*RC/RT; kp = 80*mu*(s.frac*2*np.pi*18 if s.nth == 1 else 2*np.pi*18/s.nth)
        nd = 3*s.nn; free = np.ones(nd, bool)
        if not s.free_t: free[1::3] = False
        if s.anchor:
            fl = np.where(s.Pall[:, 0] < s.RH-s.gd+1e-6)[0]
            for k in range(3): free[3*fl+k] = False
        if bonded:
            for k in range(3): free[3*s.innodes+k] = False
        elif s.free_t: free[3*(s.in2[0])+1] = False       # ribs take torque: stop rigid spin
        cn = np.zeros(0, int); cR = 1.
        if cord:
            cR, zs, EA = cord; ring = np.array([np.argmin(np.hypot(s.P2[:, 0]-cR, s.P2[:, 1]-q)) for q in zs]); cn = np.concatenate([ring+s.n2*k for k in range(len(s.th))]); cR = s.P2[ring, 0].mean(); kc = EA/cR*(s.frac*2*np.pi if s.nth == 1 else 2*np.pi/s.nth)
        neck = (s.RZ[:, :, 0].mean(1) < s.RH); mue = np.where(neck, mu*s.neckfrac, mu); ex = lambda v: (s.RZ, s.T, mue, w, cor, wb)
        def E(v):
            e = float(np.sum(s.en(v[s.d], *ex(v))))
            if not bonded: e += kp*float(np.sum(s.cp(v[s.cd], *s.cargs, s.fl)))
            if len(cn): e += .5*kc*np.sum(np.maximum(v[3*cn], 0)**2)
            return e
        fi = np.where(free)[0]; e0 = E(u)
        for it in range(maxit):
            g = np.bincount(s.d.ravel(), np.asarray(s.g(u[s.d], *ex(u))).ravel(), nd); H = np.asarray(s.H(u[s.d], *ex(u)))
            I, J, V = [s.I], [s.J], [H.ravel()]
            if not bonded:
                cg = kp*np.asarray(s.cg(u[s.cd], *s.cargs, s.fl)); cH = kp*np.asarray(s.cH(u[s.cd], *s.cargs, s.fl)); dd = s.cd
                np.add.at(g, dd, cg); I.append(np.repeat(dd, 4, 1).ravel()); J.append(np.tile(dd, (1, 4)).ravel()); V.append(cH.ravel())
            if len(cn): a = u[3*cn] > 0; g[3*cn] += kc*u[3*cn]*a; I.append(3*cn); J.append(3*cn); V.append(kc*a)
            K = sp.csr_matrix((np.concatenate(V), (np.concatenate(I), np.concatenate(J))), (nd, nd))[fi][:, fi]; K = K+1e-7*mu*sp.eye(len(fi)); K.sort_indices()
            dx = s.solver.solve(sp.csr_matrix(K), -g[fi]); 
            if not np.all(np.isfinite(dx)): return u, False
            sl = g[fi] @ dx
            lam = 1e-3*np.median(K.diagonal())
            while sl > 0 or np.abs(dx).max() > 3:              # indefinite tangent: shift until it is a sane descent direction
                Ks = sp.csr_matrix(K+lam*sp.eye(len(fi))); Ks.sort_indices(); dx = s.solver.solve(Ks, -g[fi]); sl = g[fi] @ dx; lam *= 4
            m = np.abs(dx).max(); t = min(1., .4/m); st = np.zeros(nd); st[fi] = dx
            while t > 1e-5:
                e1 = E(u+t*st)
                if np.isfinite(e1) and e1 <= e0+1e-4*t*sl+1e-13: break
                t *= .5
            else: return u, np.abs(g[fi]).max() < 1e-4*s.gref(u, ex)
            u = u+t*st; e0 = E(u)
            if verbose: print(it, m, t, e0)
            if np.abs(u).max() > 4.5: return u, False
            if m < 1e-4: return u, True
        return u, m < 1e-3
    def gref(s, u, ex): return np.abs(np.asarray(s.g(u[s.d], *ex(u)))).max()
    def report(s, u, grade):
        mu = MU[grade] if isinstance(grade, str) else grade; U = u.reshape(-1, 3); x = s.RZ+U[s.E][:, :, [0, 2]]
        R = s.RZ[:, :, 0]; ct, st = np.cos(s.T), np.sin(s.T); X = np.stack([R*ct, R*st, s.RZ[:, :, 1]], 2); ue = U[s.E]
        y = np.stack([(R+ue[:, :, 0])*ct-ue[:, :, 1]*st, (R+ue[:, :, 0])*st+ue[:, :, 1]*ct, s.RZ[:, :, 1]+ue[:, :, 2]], 2)
        dN0 = s.dN.mean(0); Jx = dN0 @ X; F = np.einsum('eja,eai->eij', np.linalg.solve(Jx, np.broadcast_to(dN0, (len(X), 3, 8))), y)
        lam = np.linalg.svd(F, compute_uv=False)[:, 0]
        od = np.abs(s.Pall[:, 0]-RT) < 1e-6; b = U[s.innodes]; lift = s.Pall[s.innodes][:, 0]+b[:, 0]
        land = np.abs(s.Pall[s.innodes][:, 0]-s.RH) < 1e-6
        return dict(growth_max=U[od, 0].max(), growth_min=U[od, 0].min(), lift_max=b[land, 0].max(), out=U[:, 2][s.Pall[:, 1] > s.W-1e-6].max(), inb=-U[:, 2][s.Pall[:, 1] < 1e-6].min(), stretch_max=lam.max(), lam=lam, F=F)
def ramp(t, grade, rpms, cor=0., bonded=False, cord=None):
    u = np.zeros(3*t.nn); out = {}
    for r in rpms:
        u2, ok = t.solve(u, grade, r, cor, bonded, cord)
        if not ok:
            u2, ok = u, True
            for q in np.linspace(max(out) if out else 0, r, 4)[1:]:
                u2, ok = t.solve(u2, grade, q, cor, bonded, cord)
                if not ok: break
        if not ok: out[r] = None; break
        u = u2; out[r] = (t.report(u, grade), u)
    return out
def show(tag, o):
    for r, v in o.items(): print(f'{tag:34s} {r:5.0f} rpm ', 'NO EQUILIBRIUM (tread leaves hub)' if v is None else 'OD growth %.2f..%.2f  land lift %.2f  outboard %.2f  inboard %.2f  max stretch %.2f' % tuple(v[0][k] for k in ('growth_min', 'growth_max', 'lift_max', 'out', 'inb', 'stretch_max')), flush=True)
