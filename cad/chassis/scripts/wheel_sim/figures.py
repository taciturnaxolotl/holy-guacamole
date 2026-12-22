"""Figures for the README: figures.py <work dir with hub_fea.py output> <old hub .step> <old tag> <new tag> [hub|stress|tread|mould ...]
Writes img/hub.png (old and new hub), img/hub_stress.png (reversing load at 4000 rpm), img/tread.png (tread cross-sections)
and ../../../fab/wheel_mould/mould.png (exploded mould). Names after the tags pick which ones; none means all."""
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
        if l[0] == '*': mode = l.split(',')[0].strip(); 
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
    """exploded mould, bottom to top: push-out stand beside the base; then ring, hub with its line, lid"""
    import cadquery as cq; sys.path.insert(0, os.path.join(H, '..')); import wheel_v33 as W
    def P(w, x=0, y=0, z=0): v, t = w.val().tessellate(.03, .15); return poly(np.array([p.toTuple() for p in v])+[x, y, z], np.array(t))
    line = None
    for z in W.CORD_Z: q = cq.Workplane('XZ').center(W.R_H+W.RIB_H-.1, z).circle(.18).revolve(360, (-(W.R_H+W.RIB_H-.1), 0, 0), (-(W.R_H+W.RIB_H-.1), 1, 0)); line = q if line is None else line.add(q)
    lines = [P(cq.Workplane('XY').newObject([v]), z=34) for v in line.vals()]
    parts = [P(W.base), P(W.hub, z=34)]+lines+[P(W.ring, z=12), P(W.lid, z=60), P(W.pusher, x=-30, y=-54, z=16)]
    cols = ['#a9b4c2', '#4a4c52']+['#e8c33a']*len(lines)+['#7f9fc4']+['#a9b4c2', '#7fae8a']
    im = shot(parts, cols, size=(1500, 1300), view=(1., -.55, .62), focus=(-13, -24, 33), scale=62, up=(0, 0, 1))
    fig, ax = plt.subplots(figsize=(9.2, 8)); fig.subplots_adjust(0, 0, 1, 1); ax.imshow(im); ax.axis('off'); fig.savefig(os.path.join(H, '../../../fab/wheel_mould/mould.png'), dpi=150, facecolor='white'); plt.close(fig)

def tread():
    from tread_fea import Tread, ramp
    Z = (.75, 2., 3.5, 5.25, 6.75, 8.5, 10., 10.9)
    fig, ax = plt.subplots(2, 1, figsize=(9.6, 7.6)); fig.subplots_adjust(.02, .03, .98, .92, hspace=.22)
    for a, (title, sub, kw, cord, rs) in zip(ax, (('Old tread at 2,000 rpm', 'dovetails only, just before it lets go', {}, None, (1000, 1500, 2000)), ('New tread at 4,000 rpm', 'thinner, set back 0.6 mm, 8 turns of braided line', dict(RH=18.5, W=11.4, nd=.45), (19.0, Z, 3000.), (2000, 3000, 4000)))):
        t = Tread(h=.4, **kw); t.fric = .5; o = ramp(t, '40A', rs, 1, False, cord); u = o[rs[-1]][1].reshape(-1, 3)[:, [0, 2]]; P = t.P2; D = P+u; RH = t.RH; g = lambda q: (q[1], q[0])
        nd = kw.get('nd', 0); prof = [(0, RH)]
        for z in (4., 8.): prof += [(z-1, RH), (z-1, RH-nd), (z-1.7, RH-1.2), (z+1.7, RH-1.2), (z+1, RH-nd), (z+1, RH)]
        a.add_patch(Polygon([(0, 15.6)]+prof+[(12, RH), (12, 15.6)], fc='#56575b', ec='none')); ed = {}
        for q in t.Q2:
            for i in range(4): k = tuple(sorted((q[i], q[(i+1) % 4]))); ed[k] = ed.get(k, 0)+1
        for q in t.Q2: a.add_patch(Polygon([g(D[i]) for i in q], fc='#cf7440', ec='#cf7440', lw=.4))
        for i, j in (k for k, n in ed.items() if n == 1): a.plot(*zip(g(P[i]), g(P[j])), color=INK, lw=1, ls=(0, (3, 3)), alpha=.75)
        if cord:
            for z in Z: i = np.argmin(np.hypot(P[:, 0]-19.0, P[:, 1]-z)); a.plot(*g(D[i]), 'o', ms=6.5, mfc='white', mec=INK, mew=1)
        a.add_patch(Polygon([(12.55, 15.6), (12.55, 23), (13.1, 23), (13.1, 15.6)], fc='#c9c8c2', ec='none')); out = D[:, 1].max(); a.text(13.2, 19, 'wheel well wall', rotation=90, va='center', fontsize=9.5, color=MUTED)
        y = D[np.argmax(D[:, 1]), 0]; a.annotate('', (12.55, y), (out, y), arrowprops=dict(arrowstyle='<->', color=INK, lw=1, shrinkA=0, shrinkB=0)); a.text(12.45, y+.9, f'{12.55-out:.2f} mm left', ha='right', fontsize=9.5)
        a.text(6, 16.05, 'hub', color='white', ha='center', fontsize=10.5); a.text(-.25, 19.6, 'motor side', rotation=90, va='center', ha='right', fontsize=9.5, color=MUTED)
        a.set_xlim(-1.2, 14); a.set_ylim(15.6, 23.2); a.set_aspect('equal'); a.axis('off'); a.set_title(title, fontsize=13, weight='bold', loc='left', y=1.06); a.text(0, 1.015, sub+'. Dashed: shape at rest. Simulated, worst case, no glue bond', transform=a.transAxes, fontsize=10, color=MUTED); print(title, 'left', 12.55-out)
    fig.savefig(os.path.join(IMG, 'tread.png'), dpi=180, facecolor='white')

if __name__ == '__main__':
    os.makedirs(IMG, exist_ok=True); w, old, ot, nt = sys.argv[1:5]; new = os.path.join(H, '../../step/wheel_hub.step')
    pick = sys.argv[5:] or ['hub', 'stress', 'tread', 'mould']
    if 'hub' in pick: pair([shot([step_poly(p)], ['#8a8c92']) for p in (old, new)], ('Old hub', 'New hub'), ('five flat spokes, 3 mm tall', 'six ribs, 9 mm tall'), 'hub.png')
    if 'stress' in pick: pair([shot([ccx_poly(os.path.join(w, t), 1)], cmap=SEQ, flat=True, view=(-.25, .4, -1.)) for t in (ot, nt)], ('Old hub', 'New hub'), ('motor side, peak about 49 MPa', 'motor side, peak about 16 MPa'), 'hub_stress.png', bar=True)
    if 'tread' in pick: tread()
    if 'mould' in pick: mould()
