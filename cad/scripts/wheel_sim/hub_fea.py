#!/usr/bin/env python3
"""Linear ccx FEA of the wheel hub. Units mm, N, MPa, tonne, s. Unit load cases, combined afterwards.
Fixed: the boss's face on the motor bell, under the 3 screws, and the bearing stub held radially by the MR128 (NOSTUB=1 frees it).
cases: spin4000 (own spin + tread pull on the rim), cor4000 (reversing Coriolis load, hub + tread), land_r (100 N radial, patch at mid width),
land_o (100 N radial at the outboard edge), side (100 N axial at one rim spot, inboard push)."""
import sys, os, subprocess, numpy as np, gmsh, math
step, E, nu, rho, h, tag = sys.argv[1], float(sys.argv[2]), .38, float(sys.argv[3])*1e-9, float(sys.argv[4]), sys.argv[5]
gmsh.initialize(); gmsh.option.setNumber('General.Terminal', 0); gmsh.model.occ.importShapes(step); gmsh.model.occ.synchronize()
for k, v in (('MeshSizeMin', h*.4), ('MeshSizeMax', h), ('MeshSizeFromCurvature', 10), ('ElementOrder', 2), ('SecondOrderLinear', 1), ('Optimize', 1)): gmsh.option.setNumber('Mesh.'+k, v)

for a2, a3 in ((6, 1), (1, 1), (5, 1), (6, 10)):
    try: gmsh.model.mesh.clear(); gmsh.option.setNumber('Mesh.Algorithm', a2); gmsh.option.setNumber('Mesh.Algorithm3D', a3); gmsh.model.mesh.generate(3); break
    except Exception as e: print('mesher', a2, a3, str(e)[:70])
nt, nc, _ = gmsh.model.mesh.getNodes(); X = nc.reshape(-1, 3); et, _, en = gmsh.model.mesh.getElements(3)
T = np.array(en[list(et).index(11)]).reshape(-1, 10)[:, [0, 1, 2, 3, 4, 5, 6, 7, 9, 8]]; gmsh.finalize()
o = np.argsort(nt); T = o[np.searchsorted(nt, T, sorter=o)]; us = np.unique(T); m = -np.ones(len(X), int); m[us] = np.arange(len(us)); X = X[us]; T = m[T]
C = X[T[:, :4]]; V = np.abs(np.einsum('ij,ij->i', np.cross(C[:, 1]-C[:, 0], C[:, 2]-C[:, 0]), C[:, 3]-C[:, 0]))/6
r = np.hypot(X[:, 0], X[:, 1]); th = np.arctan2(X[:, 1], X[:, 0]); z = X[:, 2]
wb = 4000*math.pi/30; w = wb*57.45/21; Mn = np.zeros(len(X)); np.add.at(Mn, T[:, 4:].ravel(), np.repeat(V*rho/6, 6))
fix = np.zeros(len(X), bool)
for k in range(3): a = math.radians(120*k+90); fix |= (np.abs(z-z.min()) < 1e-6) & (np.hypot(X[:, 0]-6*math.cos(a), X[:, 1]-6*math.sin(a)) < 2.0)
RH = float(os.environ.get('RH', 17.55)); mt = float(os.environ.get('MT', 4.9e-6))   # where the tread pulls: everything outside RH (hoops and flange), tread mass (line-wound wheel: RH=18.5 MT=4.2e-6 GAP=30)
HOOP = float(os.environ.get('HOOP', 1.))                # share of the tread's outward pull the hub carries (on the line-wound wheel, the line took the rest)
GAP = float(os.environ.get('GAP', 15.))                  # angle midway between two posts
rim = (r > RH-.05) & (z > -1e-6) & (z < 12.001); rt = (RH+21)/2; F = {}
def dist(mask, vec): f = np.zeros((len(X), 3)); f[mask] = np.asarray(vec)/mask.sum(); return f
er = np.stack([np.cos(th), np.sin(th), 0*th], 1); ez = np.array([0, 0, 1.])
f = Mn[:, None]*w*w*r[:, None]*er+Mn[:, None]*wb*wb*(51.45+z)[:, None]*ez; n = rim.sum(); f[rim] += HOOP*mt*w*w*rt*er[rim]/n; f[rim] += mt*wb*wb*57.45*ez/n; F['spin4000'] = f
f = 2*wb*w*(Mn*r*np.sin(th))[:, None]*ez; f[rim] += 2*wb*w*mt*rt*(np.sin(th[rim]))[:, None]*ez/n; F['cor4000'] = f
def patch(a, z0, z1): d = np.abs((np.degrees(th)-a+180) % 360-180); return rim & (d < 12) & (z >= z0) & (z <= z1)
for a, nm in ((0, 'spoke'), (GAP, 'gap')):
    F[f'land_mid_{nm}'] = dist(patch(a, 0, 12), (-100*math.cos(math.radians(a)), -100*math.sin(math.radians(a)), 0)); F[f'land_edge_{nm}'] = dist(patch(a, 8.9, 12.01), (-100*math.cos(math.radians(a)), -100*math.sin(math.radians(a)), 0))
    F[f'side_{nm}'] = dist((r > 16.1) & (np.abs(z-z[r > 16.1].max()) < .01) & (np.abs((np.degrees(th)-a+180) % 360-180) < 15), (0, 0, -100))
os.chdir(os.environ.get('WORK', '/tmp'))
with open(tag+'.inp', 'w') as q:
    q.write('*NODE,NSET=N\n'+''.join(f'{i+1},{a:.6f},{b:.6f},{c:.6f}\n' for i, (a, b, c) in enumerate(X)))
    C = X[T[:, :4]]; neg = np.einsum('ij,ij->i', np.cross(C[:, 1]-C[:, 0], C[:, 2]-C[:, 0]), C[:, 3]-C[:, 0]) < 0; T[neg] = T[neg][:, [0, 2, 1, 3, 6, 5, 4, 7, 9, 8]]
    q.write('*ELEMENT,TYPE=C3D10,ELSET=E\n'+''.join(f'{i+1},'+','.join(str(k+1) for k in t)+'\n' for i, t in enumerate(T)))
    q.write('*NSET,NSET=FIX\n'+''.join(f'{i+1},\n' for i in np.where(fix)[0])+f'*MATERIAL,NAME=M\n*ELASTIC\n{E},{nu}\n*SOLID SECTION,ELSET=E,MATERIAL=M\n*BOUNDARY\nFIX,1,3\n'+('' if os.environ.get('NOSTUB') else ''.join(f'{i+1},1,2\n' for i in np.where((np.abs(r-4) < .02) & (z > 12.3) & (z < 15.6))[0])))
    for k, f in F.items():
        q.write('*STEP\n*STATIC\n*CLOAD,OP=NEW\n'+''.join(f'{i+1},{d+1},{f[i, d]:.6e}\n' for i in np.where(np.abs(f).max(1) > 0)[0] for d in range(3) if f[i, d])+'*EL PRINT,ELSET=E\nS\n*NODE PRINT,NSET=N\nU\n*END STEP\n')
print(tag, len(X), 'nodes', len(T), 'tets', flush=True)
subprocess.run(['ccx', '-i', tag], capture_output=True)
L = open(tag+'.dat').read().split('\n'); blk = []; cur = None
for l in L:
    if 'stresses' in l or 'displacements' in l: cur = []; blk.append(cur)
    elif cur is not None and l.split()[:1] and l.split()[0].isdigit(): cur.append(l)
cen = X[T[:, :4]].mean(1)
for i, k in enumerate(F):
    S = np.array([l.split()[2:8] for l in blk[2*i]], float); el = np.array([l.split()[0] for l in blk[2*i]], int)-1; U = np.array([l.split()[1:4] for l in blk[2*i+1]], float)
    M = np.zeros((len(S), 3, 3)); M[:, 0, 0], M[:, 1, 1], M[:, 2, 2] = S[:, :3].T; M[:, 0, 1] = M[:, 1, 0] = S[:, 3]; M[:, 0, 2] = M[:, 2, 0] = S[:, 4]; M[:, 1, 2] = M[:, 2, 1] = S[:, 5]
    vm = np.sqrt(.5*((S[:, 0]-S[:, 1])**2+(S[:, 1]-S[:, 2])**2+(S[:, 2]-S[:, 0])**2)+3*(S[:, 3:]**2).sum(1)); p1 = np.linalg.eigvalsh(M)[:, 2]
    v = V[el]/4; s = np.argsort(-vm); j = s[np.searchsorted(np.cumsum(v[s]), .3)]; s2 = np.argsort(-S[:, 2]); jz = s2[np.searchsorted(np.cumsum(v[s2]), .3)]  # peak after discarding the hottest 0.3 mm3 (singular corners)
    hot = cen[el[j]]
    print(f'{k:18s} vM {vm[j]:6.2f} (raw {vm.max():6.2f})  layer-normal tension {S[jz, 2]:6.2f}  max u {np.linalg.norm(U, axis=1).max():.3f}  at r {np.hypot(*hot[:2]):.1f} z {hot[2]:.1f} ang {np.degrees(np.arctan2(hot[1], hot[0])):.0f}', flush=True)
