"""Figures for the README: figures.py <work dir with hub_fea.py output> <old hub .step> <old tag> <new tag> [hub|stress|tread|mould|pour ...]
Writes img/hub.png (old and new hub), img/hub_stress.png (reversing load at 4000 rpm), img/tread.png (tread cross-sections)
and ../../parts/wheel/mould/{mould,section}.png (exploded mould, section through it closed). Names after the tags pick which ones; none means all."""
import sys, os; H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, H)
import numpy as np, vtk, matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
from vtk.util.numpy_support import numpy_to_vtk, vtk_to_numpy
from matplotlib.colors import LinearSegmentedColormap
from matplotlib.cm import ScalarMappable
from matplotlib.patches import Polygon
IMG = os.path.join(H, 'img'); INK, MUTED = '#0b0b0b', '#52514e'; plt.rcParams.update({'font.family': 'DejaVu Sans', 'text.color': INK})
SEQ = LinearSegmentedColormap.from_list('b', ['#cde2fb', '#6da7ec', '#2a78d6', '#184f95', '#0d366b'])

def shot(polys, colors=None, cmap=None, vmax=50, size=(1100, 950), view=(-.3, -.5, 1.), flat=False, focus=(0, 0, 6), scale=21.6, up=(0, 1, 0)):
    """one shaded picture of a list of vtkPolyData, transparent background"""
    ren = vtk.vtkRenderer(); ren.SetBackgroundAlpha(0); ren.SetBackground(1, 1, 1); win = vtk.vtkRenderWindow(); win.SetOffScreenRendering(1); win.SetAlphaBitPlanes(1); win.SetMultiSamples(8); win.SetSize(*size); win.AddRenderer(ren)
    for i, p in enumerate(polys):
        n = vtk.vtkPolyDataNormals(); n.SetInputData(p); n.SetFeatureAngle(30); m = vtk.vtkPolyDataMapper(); m.SetInputConnection(n.GetOutputPort()); a = vtk.vtkActor(); a.SetMapper(m); q = a.GetProperty(); q.SetAmbient(.75 if flat else .3); q.SetDiffuse(.3 if flat else .8); q.SetSpecular(0)
        if cmap:
            t = vtk.vtkLookupTable(); t.SetNumberOfTableValues(256); t.SetRange(0, vmax); [t.SetTableValue(k, *cmap(k/255)) for k in range(256)]; t.Build(); m.SetLookupTable(t); m.SetScalarRange(0, vmax); m.SetInterpolateScalarsBeforeMapping(1)
        else: m.ScalarVisibilityOff(); q.SetColor(*[int(colors[i][j:j+2], 16)/255 for j in (1, 3, 5)])
        ren.AddActor(a)
    if not flat:
        for d, k in (((-60, 40, 60), .75), ((70, -60, 50), .35)): l = vtk.vtkLight(); l.SetLightTypeToSceneLight(); l.SetPosition(*d); l.SetFocalPoint(0, 0, 6); l.SetIntensity(k); ren.AddLight(l)
    c = ren.GetActiveCamera(); c.SetFocalPoint(*focus); c.SetPosition(*(np.array(view)*100+focus)); c.SetViewUp(*up); c.ParallelProjectionOn(); ren.ResetCamera(); c.SetParallelScale(scale); ren.ResetCameraClippingRange(); win.Render()
    w = vtk.vtkWindowToImageFilter(); w.SetInput(win); w.SetInputBufferTypeToRGBA(); w.ReadFrontBufferOff(); w.Update(); im = w.GetOutput(); d = im.GetDimensions(); return vtk_to_numpy(im.GetPointData().GetScalars()).reshape(d[1], d[0], 4)[::-1]

def step_poly(path):
    import cadquery as cq
    v, t = cq.importers.importStep(path).val().tessellate(.02, .1); return poly(np.array([p.toTuple() for p in v]), np.array(t))
def poly(X, T, s=None):
    p = vtk.vtkPolyData(); q = vtk.vtkPoints(); q.SetData(numpy_to_vtk(X, deep=1)); c = vtk.vtkCellArray(); [c.InsertNextCell(3, list(map(int, t))) for t in T]; p.SetPoints(q); p.SetPolys(c)
    if s is not None: p.GetPointData().SetScalars(numpy_to_vtk(s, deep=1))
    return p

def ccx_poly(tag, case):
    """surface of the mesh, coloured by von Mises stress (worst point in each element, averaged at the nodes) of one load case"""
    X, T, mode = [], [], None
    for l in open(tag+'.inp'):
        if l[0] == '*': mode = l.split(',')[0].strip()
        elif mode == '*NODE': X.append([float(a) for a in l.split(',')[1:4]])
        elif mode == '*ELEMENT': T.append([int(a)-1 for a in l.split(',')[1:11]])
        if l.startswith('*NSET'): break
    X, T = np.array(X), np.array(T); k = -1; S = []
    for l in open(tag+'.dat'):
        if 'stresses' in l: k += 1; on = True
        elif 'displacements' in l: on = False
        elif k == case and on and l.split()[:1] and l.split()[0].isdigit(): S.append([float(a) for a in l.split()])
        if k > case: break
    S = np.array(S); e = S[:, 0].astype(int)-1; s = S[:, 2:]; vm = np.sqrt(.5*((s[:, 0]-s[:, 1])**2+(s[:, 1]-s[:, 2])**2+(s[:, 2]-s[:, 0])**2)+3*(s[:, 3:]**2).sum(1))
    el = np.zeros(len(T)); np.maximum.at(el, e, vm); c4 = T[:, :4]; nd = np.bincount(c4.ravel(), np.repeat(el, 4), len(X))/np.maximum(np.bincount(c4.ravel(), minlength=len(X)), 1)
    f = np.vstack([c4[:, i] for i in ([0, 1, 2], [0, 1, 3], [1, 2, 3], [0, 2, 3])]); u, i, n = np.unique(np.sort(f, 1), axis=0, return_index=True, return_counts=True); return poly(X, f[i[n == 1]], nd)

def pair(ims, titles, subs, out, bar=False, transparent=True):
    fig, ax = plt.subplots(1, 2, figsize=(9.6, 4.9 if not bar else 5.3)); fig.subplots_adjust(0.01, .02 if not bar else .15, .99, .84, .03)
    for a, im, t, s in zip(ax, ims, titles, subs): a.imshow(im); a.axis('off'); a.set_title(t, fontsize=13, weight='bold', y=1.085); a.text(.5, 1.035, s, transform=a.transAxes, ha='center', fontsize=10, color=MUTED)
    if bar:
        c = fig.add_axes([.3, .09, .4, .025]); b = fig.colorbar(ScalarMappable(matplotlib.colors.Normalize(0, 50), SEQ), cax=c, orientation='horizontal'); b.outline.set_visible(False); c.tick_params(length=0, labelsize=9, colors=MUTED); c.set_xlabel('stress that reverses every wheel turn, MPa (4000 rpm)', fontsize=9.5, color=MUTED)
    fig.savefig(os.path.join(IMG, out), dpi=180, facecolor='white'); plt.close(fig)

def mould():
    """the mould opened: one half, two hubs (can face up) with their caps, the other half swung away"""
    sys.path.insert(0, os.path.join(H, '../generate')); import wheel_v33 as W
    def P(w, x=0, y=0, z=0): v, t = w.val().tessellate(.03, .15); return poly(np.array([p.toTuple() for p in v])*[1, -1, -1]+[x, y, z], np.array(t))
    wheels = lambda up: [P(q, x=x, z=z) for x in (W.CX, -W.CX) for q, z in ((W.hub, up), (W.cap, 2.3*up))]     # after the flip, half lies on the -y side and half2 on the +y side
    cols = ['#7f9fc4', '#6b8bb0']+['#4a4c52', '#c3ccd6']*2; kw = dict(size=(1900, 1000), scale=58, up=(0, 0, 1))
    a = shot([P(W.half), P(W.half2)]+wheels(0), cols, view=(.35, -1., .95), focus=(0, 0, 0), **kw)
    b = shot([P(W.half, y=-38), P(W.half2, y=38)]+wheels(22), cols, view=(.35, -1., 1.25), focus=(0, 0, 0), **{**kw, 'size': (1900, 1300), 'scale': 84})
    fig, ax = plt.subplots(2, 1, figsize=(10, 12.6), height_ratios=(1000, 1300)); fig.subplots_adjust(0, 0, 1, .97, hspace=.05)
    for q, im, t in zip(ax, (a, b), ('Closed, ready to pour', 'Opened: the halves pull apart sideways')): q.imshow(im); q.axis('off'); q.set_title(t, fontsize=14, weight='bold', loc='left', x=.04, color=INK)
    fig.savefig(os.path.join(H, '../../parts/wheel/mould/mould.png'), dpi=150, facecolor='white'); plt.close(fig)

def pour():
    """section along the split of the closed mould"""
    import cadquery as cq; sys.path.insert(0, os.path.join(H, '../generate')); import wheel_v33 as W
    from matplotlib.path import Path; from matplotlib.patches import PathPatch
    fig, ax = plt.subplots(figsize=(12, 6.7)); fig.subplots_adjust(.01, .01, .99, .9)
    def sec(w, col, zo, y=0.):
        for f in w.intersect(cq.Workplane('XY').box(200, .02, 120).translate((0, y, 0))).faces('<Y').vals():
            vs, cs = [], []
            for wr in [f.outerWire()]+f.innerWires():
                p = [(q.x, -q.z) for q in (wr.positionAt(t) for t in np.linspace(0, 1, 1200))]; vs += p+[p[0]]; cs += [Path.MOVETO]+[Path.LINETO]*(len(p)-1)+[Path.CLOSEPOLY]
            ax.add_patch(PathPatch(Path(vs, cs), fc=col, ec=col, lw=.3, zorder=zo))
    sec(W.block.cut(W.basin).cut(W.gate), '#7f9fc4', 1)
    rub = W.basin.union(W.gate).intersect(W.slab(60, 40, 0, 40))
    for x in (W.CX, -W.CX): rub = rub.cut(W.cav.translate((x, 0, 0)))
    sec(rub, '#cf7440', 2)
    for x in (W.CX, -W.CX):
        for w, c, z in ((W.cap, '#a9b4c2', 1), (W.washer, '#7fae8a', 4), (W.tread, '#cf7440', 2), (W.hub, '#4a4c52', 3)): sec(w.rotate((0, 0, 0), (0, 0, 1), 15).translate((x, 0, 0)), c, z)
        for x0, x1, z0, z1 in ((-1.5, 1.5, -W.F_SEAT-W.WASH_T, 30-W.F_SEAT-W.WASH_T), (-2.75, 2.75, -W.F_SEAT-W.WASH_T-3, -W.F_SEAT-W.WASH_T), (-2.85, 2.85, W.NUT_Z, W.NUT_Z+2.4)): ax.add_patch(plt.Rectangle((x+x0, z0), x1-x0, z1-z0, fc='#c9c8c2', ec='#8f8e88', lw=.6, zorder=5))
    LEV = 4.0; full = W.basin.intersect(W.slab(60, 40, -LEV, 0))                                                # where one pour to the mark settles
    sec(full, '#cf7440', 2)
    for x in (W.CX, -W.CX): sec(W.cav.intersect(W.cyl(40, -LEV, -.1)).cut(W.cap).cut(W.cyl(16.2, -40, 1)).translate((x, 0, 0)), '#cf7440', 2)
    ax.plot([-8.3, 8.3], [W.BAS_FILL+.4]*2, color='#b0302a', lw=1.6, ls=(0, (4, 2)), zorder=6)
    def note(t, xy, at, ha='left'): ax.annotate(t, xy, at, ha=ha, va='center', fontsize=10, color=INK, arrowprops=dict(arrowstyle='-', color=MUTED, lw=.9), zorder=9)
    note('pour once,\nup to the mark', (4, W.BAS_FILL+.4), (13, 34)); note('extra rubber settles level\nhere, 21 mm below the rim', (W.CX+18.7, 3), (77, 12)); note('gates: cut the plug\noff each tread', (11, -8), (-20, -30), 'right'); note('hoops', (W.CX+18.3, -4.8), (77, -6)); note('air leaves round the lid', (-W.CX-21.1, 0), (-W.CX-10, 34), 'center'); note('M3 bolt on a\nprinted washer', (W.CX+3, -22), (77, -20)); note('cap and lid', (-W.CX-10, 5), (-77, 9), 'right'); note('hub, motor side up', (-W.CX-14, -3), (-77, -8), 'right')
    ax.set_xlim(-108, 116); ax.set_ylim(-35, 40); ax.set_aspect('equal'); ax.axis('off'); ax.set_title('Section along the split of the closed mould, after the pour has settled', fontsize=13, weight='bold', loc='left', x=.02)
    fig.savefig(os.path.join(H, '../../parts/wheel/mould/section.png'), dpi=170, facecolor='white'); plt.close(fig)

def fill(work):
    """rubber round the hoops, poured on from the top and rising from the gate (pour_sim.py)"""
    from pour_sim import load, trapped; from matplotlib.colors import ListedColormap
    fig, ax = plt.subplots(2, 4, figsize=(9.6, 8.4)); fig.subplots_adjust(.01, .02, .99, .9, wspace=.05, hspace=.22); cm = ListedColormap(['#ffffff', '#cf7440']); cm.set_bad('#7f9fc4')
    for a, c, name, pick in ((ax[0], 'over', 'Poured in from the top', (0, 2, 5, 10)), (ax[1], 'below', 'Rising from the gate', (3, 10, 16, 24))):
        x, y, o = load(os.path.join(work, c))
        for q, t in zip(a, pick):
            s, G = min(o, key=lambda v: abs(v[0]-t)); q.pcolormesh(x, y, np.ma.masked_invalid(np.where(np.isnan(G), np.nan, G > .5)), cmap=cm, vmin=0, vmax=1, rasterized=True); q.set_aspect('equal'); q.set_ylim(0, 19); q.set_xlim(16.2, 23.1); q.set_xticks([]); q.set_yticks([]); q.set_title(f'{s:.0f} s', fontsize=10, color=MUTED); q.axhline(11, color=MUTED, lw=.7, ls=':')
            for z in (1, 4.1, 7.3): q.add_patch(plt.Rectangle((17.6, 9.6-z), 1.4, 1.4, fc='#4a4c52', ec='none'))
            q.add_patch(plt.Rectangle((16.2, 0), 2.8, .6, fc='#4a4c52', ec='none'))
        a[0].text(0, 1.1, name, transform=a[0].transAxes, fontsize=13, weight='bold', color=INK)
    fig.savefig(os.path.join(IMG, 'fill.png'), dpi=150, facecolor='white'); plt.close(fig)

def groove():
    """keyhole-groove hub, cut across the axle, as cast and at 3000 rpm"""
    from groove_fea import Groove; from matplotlib.collections import PolyCollection
    t = Groove(17.5, 20, 1.6, 2.6, .25); u = np.zeros(2*len(t.P)); fig, ax = plt.subplots(1, 2, figsize=(9.6, 4.3)); fig.subplots_adjust(.01, .01, .99, .88)
    for rpm in (1500, 2500, 3000): u, ok = t.solve(u, rpm); assert ok
    for a, v, n in ((ax[0], 0*u, 'As cast'), (ax[1], u, 'At 3000 rpm')):
        X = t.P+v.reshape(-1, 2); th = np.linspace(-.35, .35, 200); a.fill(np.r_[17.5*np.sin(th), 14*np.sin(th[::-1])], np.r_[17.5*np.cos(th), 14*np.cos(th[::-1])], color='#4a4c52', lw=0)
        for k in (-1, 0, 1):
            c, s = np.cos(2*t.half*k), np.sin(2*t.half*k); M = np.array([[c, -s], [s, c]])
            q = np.linspace(0, 2*np.pi, 60); a.fill(*(np.c_[1.3*np.sin(q), t.yc+1.3*np.cos(q)] @ M).T, color='white', lw=0); a.fill(*(np.array([(-.8, t.yc), (.8, t.yc), (.8, 17.6), (-.8, 17.6)]) @ M).T, color='white', lw=0)
            for m in (1, -1): a.add_collection(PolyCollection((X*[m, 1])[t.Q] @ M, facecolors='#cf7440', edgecolors='#cf7440', lw=.3))
        a.set_xlim(-5, 5); a.set_ylim(14.2, 22.2); a.set_aspect('equal'); a.axis('off'); a.set_title(n, fontsize=12, weight='bold', loc='left', color=INK)
    fig.savefig(os.path.join(IMG, 'groove.png'), dpi=150, facecolor='white'); plt.close(fig)

def tread():
    """previous and current tread at 4000 rpm in the worst slice, against the frame's end wall and lip"""
    from tread_fea import Tread, ramp, LINED, CORD8
    from cage_fea import Cage, CASES, LIP_R
    fig, ax = plt.subplots(2, 1, figsize=(9.6, 8.6)); fig.subplots_adjust(.02, .03, .98, .92, hspace=.2); g = lambda q: (q[1], q[0])
    old = Tread(h=.4, **LINED); new = Cage(h=.4, **CASES['current'][0]); sol = CASES['current'][0]['solids'][1:]
    for a, (title, sub, t, cord) in zip(ax, (('Previous tread at 4,000 rpm', '2.5 mm thick, 8 turns of fishing line', old, CORD8), ('New tread at 4,000 rpm', '4.8 mm thick, three printed hoops', new, None))):
        t.fric = .5; o = ramp(t, '40A', (2000, 3000, 4000), 1, False, cord); u = o[4000][1].reshape(-1, 3)[:, [0, 2]]; P = t.P2; D = P+u
        if cord:
            prof = [(0, 18.5)]
            for z in (4., 8.): prof += [(z-1, 18.5), (z-1, 18.05), (z-1.7, 17.3), (z+1.7, 17.3), (z+1, 18.05), (z+1, 18.5)]
            a.add_patch(Polygon([(0, 14.9)]+prof+[(12, 18.5), (12, 14.9)], fc='#56575b', ec='none'))
        else:
            a.add_patch(Polygon([(0, 14.9), (0, 16.2), (10.4, 16.2), (10.4, 19), (11, 19), (12, 17.2), (12, 14.9)], fc='#56575b', ec='none')); [a.add_patch(plt.Rectangle((q[2], q[0]), q[3]-q[2], q[1]-q[0], fc='#56575b', ec='none', zorder=3)) for q in sol]
        ed = {}
        for q in t.Q2:
            for i in range(4): k = tuple(sorted((q[i], q[(i+1) % 4]))); ed[k] = ed.get(k, 0)+1
        for q in t.Q2: a.add_patch(Polygon([g(D[i]) for i in q], fc='#cf7440', ec='#cf7440', lw=.4))
        for i, j in (k for k, n in ed.items() if n == 1): a.plot(*zip(g(P[i]), g(P[j])), color=INK, lw=1, ls=(0, (3, 3)), alpha=.75, zorder=4)
        if cord:
            for z in CORD8[1]: i = np.argmin(np.hypot(P[:, 0]-19.0, P[:, 1]-z)); a.plot(*g(D[i]), 'o', ms=6.5, mfc='white', mec=INK, mew=1)
        r = np.linspace(13.9, 22.6, 60); lip = np.sqrt(LIP_R**2-(r**2-13.5**2))-51.45
        a.add_patch(Polygon([(12.6, 14.9), (12.6, 22.6), (13.2, 22.6), (13.2, 14.9)], fc='#c9c8c2', ec='none')); m = r > 14.9; a.add_patch(Polygon([(12.6, 14.9)]+list(zip(lip[m], r[m]))+[(12.6, 22.6)], fc='#8f8e88', ec='none', alpha=.55, zorder=5))
        a.text(13.3, 18.7, 'wheel well wall', rotation=90, va='center', fontsize=9.5, color=MUTED); a.annotate('frame lip', (11.9, 20.7), (13.9, 21.9), fontsize=9.5, color=MUTED, va='center', arrowprops=dict(arrowstyle='-', color=MUTED, lw=.9), zorder=6)
        a.text(6, 15.4, 'hub', color='white', ha='center', fontsize=10.5); a.text(-.35, 18.6, 'motor side', rotation=90, va='center', ha='right', fontsize=9.5, color=MUTED)
        a.set_xlim(-1.2, 16); a.set_ylim(14.9, 22.9); a.set_aspect('equal'); a.axis('off'); a.set_title(title, fontsize=13, weight='bold', loc='left', y=1.06); a.text(0, 1.015, sub+'. Dashed: shape at rest. Simulated, worst slice, no glue bond', transform=a.transAxes, fontsize=10, color=MUTED)
    fig.savefig(os.path.join(IMG, 'tread.png'), dpi=180, facecolor='white')

if __name__ == '__main__':
    os.makedirs(IMG, exist_ok=True); w, old, ot, nt = sys.argv[1:5]; new = os.path.join(H, '../../parts/wheel/hub.step')
    pick = sys.argv[5:] or ['hub', 'stress', 'tread', 'mould', 'pour']
    if 'hub' in pick: pair([shot([step_poly(p)], ['#8a8c92'], view=(-.35, -1., .75), up=(0, 0, 1), size=(1100, 800), scale=17) for p in (old, new)], ('Previous hub', 'New hub'), ('Ø37, dovetails and line notches', 'Ø32.4, three printed hoops on 18 posts'), 'hub.png')
    if 'stress' in pick: pair([shot([ccx_poly(os.path.join(w, t), 1)], cmap=SEQ, flat=True, view=(-.25, .4, -1.)) for t in (ot, nt)], ('Previous hub', 'New hub'), ('motor side, peak about 16 MPa', 'motor side, peak about 17 MPa'), 'hub_stress.png', bar=True)
    if 'tread' in pick: tread()
    if 'mould' in pick: mould()
    if 'pour' in pick: pour()
    if 'fill' in pick: fill(os.path.join(w, 'pour'))
    if 'groove' in pick: groove()
