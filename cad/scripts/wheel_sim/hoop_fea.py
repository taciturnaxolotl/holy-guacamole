#!/usr/bin/env python3
"""Stress in the printed hoops and posts, spinning and in a hit. Linear, a 60 degree piece of the ring on a rigid rim, quadratic tets.
spin: the rubber's pull on each hoop from cage_fea.py (N per radian), rubber left out. hit: a force on the tread through the rubber, bonded, mirrored about its middle.
usage: hoop_fea.py <hub radius> <hoop inner radius> [hoop thickness=1.4] [posts=12] [bottom of each hoop lost to sagging, mm=0]"""
import sys, numpy as np, gmsh, scipy.sparse as sp
from pypardiso import spsolve
RT, W = 21., 11.; ZH = (1., 4.1, 7.3)
def mesh(RH, r0, t, npost, sag, hh=.35, hr=1.1):
    gmsh.initialize(); gmsh.option.setNumber('General.Terminal', 0); o = gmsh.model.occ; A = np.pi/3
    def ring(a, b, z0, z1): v = o.addCylinder(0, 0, z0, 0, 0, z1-z0, b, angle=A); w = o.addCylinder(0, 0, z0-1, 0, 0, z1-z0+2, a); return o.cut([(3, v)], [(3, w)])[0]
    hub = sum((ring(r0, r0+t, z+sag, z+1.4) for z in ZH), [])+ring(RH, r0+t, 10.4, W); wedge = ring(RH, RT, 0, W)
    for k in range(-1, npost+1):
        th = 2*np.pi/npost*(k+.5)                                        # the hit lands midway between two posts
        if -.2 < th < A+.2: b = o.addBox(RH-.3, -1, 0, r0+.7-RH+.3, 2, 10.6); o.rotate([(3, b)], 0, 0, 0, 0, 0, 1, th); hub += [(3, b)]
    h = o.fuse(hub[:1], hub[1:])[0]; h = o.intersect(h, wedge, removeTool=False)[0]
    out, mp = o.fragment(h, wedge); o.synchronize(); hv = {q[1] for m in mp[:len(h)] for q in m}
    f = gmsh.model.mesh.field; s = [q[1] for q in gmsh.model.getBoundary([(3, v) for v in hv], oriented=False)]; f.add('Distance', 1); f.setNumbers(1, 'SurfacesList', s); f.setNumber(1, 'Sampling', 30)
    f.add('Threshold', 2); f.setNumber(2, 'InField', 1); f.setNumber(2, 'SizeMin', hh); f.setNumber(2, 'SizeMax', hr); f.setNumber(2, 'DistMin', .2); f.setNumber(2, 'DistMax', 2.5); f.setAsBackgroundMesh(2)
    for k in ('MeshSizeExtendFromBoundary', 'MeshSizeFromPoints', 'MeshSizeFromCurvature'): gmsh.option.setNumber('Mesh.'+k, 0)
    gmsh.option.setNumber('Mesh.ElementOrder', 2); gmsh.option.setNumber('Mesh.SecondOrderLinear', 1); gmsh.option.setNumber('Mesh.Algorithm3D', 10); gmsh.model.mesh.generate(3)
    nt, x, _ = gmsh.model.mesh.getNodes(); ix = {k: i for i, k in enumerate(nt)}; X = x.reshape(-1, 3); T = []; M = []
    for _, v in gmsh.model.getEntities(3):
        for n in gmsh.model.mesh.getElements(3, v)[2]: q = np.array([ix[k] for k in n]).reshape(-1, 10); T.append(q); M.append(np.full(len(q), v in hv))
    gmsh.finalize(); return X, np.vstack(T), np.concatenate(M)
def elast(E, nu): l, g = E*nu/(1+nu)/(1-2*nu), E/2/(1+nu); D = np.diag([2*g]*3+[g]*3); D[:3, :3] += l; return D
QP = np.array([[.58541020, .13819660, .13819660], [.13819660, .58541020, .13819660], [.13819660, .13819660, .58541020], [.13819660]*3])
def dshape(q):
    a, b, c = q; l = np.array([1-a-b-c, a, b, c]); g = np.array([[-1, -1, -1], [1, 0, 0], [0, 1, 0], [0, 0, 1.]]); e = [(0, 1), (1, 2), (2, 0), (3, 0), (2, 3), (1, 3)]     # gmsh's order
    return np.vstack([(4*l[:, None]-1)*g]+[4*(l[i]*g[j]+l[j]*g[i])[None] for i, j in e])
class Model:
    def __init__(s, RH, r0, t=1.4, npost=12, sag=0.):
        s.RH, s.r0, s.t = RH, r0, t; s.X, s.T, s.M = mesh(RH, r0, t, npost, sag); s.r = np.hypot(*s.X[:, :2].T); s.th = np.arctan2(s.X[:, 1], s.X[:, 0]); s.B = []; s.V = []
        for q in QP:
            J = np.einsum('ni,enj->eij', dshape(q), s.X[s.T]); s.V.append(np.abs(np.linalg.det(J))/24); G = np.einsum('ni,eij->enj', dshape(q), np.swapaxes(np.linalg.inv(J), 1, 2)); B = np.zeros((len(G), 6, 30))
            for a, (i, j) in enumerate(((0, 0), (1, 1), (2, 2), (0, 1), (1, 2), (0, 2))): B[:, a, i::3] += G[:, :, j]; B[:, a, j::3] += G[:, :, i] if i != j else 0
            s.B.append(B)
    def solve(s, F, E, rubber, both):
        """both: mirror planes at both ends (spin); otherwise only at the hit's middle"""
        el = np.arange(len(s.T)) if rubber else np.where(s.M)[0]; Dh, Dr = elast(E, .38), elast(1.17, .49); D = np.where(s.M[el][:, None, None], Dh, Dr)
        K = sum(np.einsum('eai,eab,ebj,e->eij', B[el], D, B[el], V[el]) for B, V in zip(s.B, s.V)); d = (3*s.T[el][:, :, None]+np.arange(3)).reshape(-1, 30); n = 3*len(s.X)
        K = sp.csr_matrix((K.ravel(), (np.repeat(d, 30, 1).ravel(), np.tile(d, (1, 30)).ravel())), (n, n)); fr = np.zeros(n, bool); fr[d.ravel()] = True; hold = s.r < s.RH+1e-4; fr[np.repeat(hold, 3)] = False
        fr[3*np.where(np.abs(s.X[:, 1]) < 1e-6)[0]+1] = False; end = np.where(np.abs(s.th-np.pi/3) < 1e-6)[0]; N = np.array([-np.sin(np.pi/3), np.cos(np.pi/3), 0])
        if both: C = sp.csr_matrix((np.tile(N, len(end)), (np.repeat(np.arange(len(end)), 3), (3*end[:, None]+np.arange(3)).ravel())), (len(end), n)); K = K+1e7*C.T@C
        i = np.where(fr)[0]; u = np.zeros(n); A = sp.csr_matrix(K[i][:, i]); A.sort_indices(); u[i] = spsolve(A, F.ravel()[i]); h = np.where(s.M)[0]; dh = (3*s.T[h][:, :, None]+np.arange(3)).reshape(-1, 30)
        S = np.concatenate([np.einsum('ab,ebi,ei->ea', Dh, B[h], u[dh]) for B in s.B]); v = np.concatenate([q[h] for q in s.V]); c = np.tile(s.X[s.T[h][:, :4]].mean(1), (4, 1)); return u.reshape(-1, 3), S, v, c
    def spin(s, loads):
        F = np.zeros_like(s.X); hn = np.zeros(len(s.X)); np.add.at(hn, s.T[s.M][:, 4:].ravel(), np.repeat(sum(s.V)[s.M]/6, 6))
        for z, (fr, fz) in zip(ZH, loads):
            m = (s.X[:, 2] > z-.01) & (s.X[:, 2] < z+1.41) & (s.r > s.r0-.01) & (s.r < s.r0+s.t+.01); q = np.where(m, hn, 0); q *= np.pi/3/q.sum(); F += q[:, None]*np.stack([fr*np.cos(s.th), fr*np.sin(s.th), 0*s.r+fz], 1)
        return F
    def hit(s, N, half=5.):
        m = (s.r > RT-1e-3) & (s.X[:, 1] < half); F = np.zeros_like(s.X); w = np.zeros(len(s.X)); w[m] = 1.; F[:, 0] = -N/2*w/w.sum(); return F, m
def peak(S, v, vm_cut=.05):
    """von Mises, tension across the layers, shear between layers; each leaves out the hottest 0.05 mm3 (sharp corners)"""
    vm = np.sqrt(.5*((S[:, 0]-S[:, 1])**2+(S[:, 1]-S[:, 2])**2+(S[:, 2]-S[:, 0])**2)+3*(S[:, 3:]**2).sum(1)); return [q[o][np.searchsorted(np.cumsum(v[o]), vm_cut)] for q in (vm, S[:, 2], np.hypot(S[:, 4], S[:, 5])) for o in (np.argsort(-q),)]
if __name__ == '__main__':
    a = list(map(float, sys.argv[1:])); m = Model(a[0], a[1], a[2] if len(a) > 2 else 1.4, int(a[3]) if len(a) > 3 else 12, a[4] if len(a) > 4 else 0.); print(sys.argv[1:], len(m.X), 'nodes', flush=True)
    HI, LO = [(7.1, 6.0), (6.0, 6.4), (7.1, 6.2)], [(5.7, -1.9), (5.7, -1.7), (8.4, -3.9)]        # 4000 rpm, the two ends of each wheel turn
    A = m.solve(m.spin(HI), 1800, False, True); B = m.solve(m.spin(LO), 1800, False, True)
    for n, S in (('spin 4000, worst moment', A[1]), ('  swing (half the difference)', (A[1]-B[1])/2)): print(f'{n:32s} von Mises %.1f  across layers %.1f  shear between layers %.1f MPa' % tuple(peak(S, A[2])))
    F, q = m.hit(100.); u, S, v, c = m.solve(F, 1800, True, False); print(f'{"hit, 100 N":32s} von Mises %.1f  across layers %.1f  shear between layers %.1f MPa' % tuple(peak(S, v)), f'  tread dents {-u[q, 0].mean():.2f} mm')
