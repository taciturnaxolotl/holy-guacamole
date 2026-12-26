#!/usr/bin/env python3
"""Pouring the tread, one slice through the gap between hub and mould: two-phase flow (OpenFOAM interFoam) round the three hoops.
Viscosity is a tenth of VytaFlex 40's 2 Pa.s, so times are a tenth of the real ones; the flow stays creeping, so its shape doesn't change. A slice can't let air out sideways round the ring, which is hard on the top pours.
usage: pour_sim.py <workdir> run | show        cases: over (poured on over the hoops, outer gap left open), across (poured fast, covers the gap), below (rises from the gate)"""
import os, re, subprocess, sys, numpy as np
from scipy.ndimage import label
MU, DX, SLOW = .2, .15, 10.
HOOPS = [(17.6, 19., 11-z-1.4, 11-z) for z in (1., 4.1, 7.3)]            # r0, r1, y0, y1; y = height above the flange's edge, 11 = fill line
AREA = 4.8*11-3*1.4**2-2.8*.6                                            # rubber in the slice, mm2
CASES = {'over': dict(H=22.5, slug=19.6, end=3.), 'across': dict(H=22.5, slug=23.1, end=3.), 'below': dict(H=15., gate=2.5, end=3.)}
def write(d, H, end, slug=None, gate=None):
    for q in ('0', 'constant', 'system'): os.makedirs(f'{d}/{q}', exist_ok=True)
    def w(p, c, b): open(f'{d}/{p}', 'w').write(f'FoamFile{{version 2.0;format ascii;class {c};object {p.split("/")[-1]};}}\n{b}\n')
    box = lambda x0, x1, y0, y1: f'box ({x0/1e3} {y0/1e3} -1) ({x1/1e3} {y1/1e3} 1);'
    side = '(1 2 6 5)'
    w('system/blockMeshDict', 'dictionary', f'scale 0.001; vertices ((16.2 0 0) (23.1 0 0) (23.1 {H} 0) (16.2 {H} 0) (16.2 0 1) (23.1 0 1) (23.1 {H} 1) (16.2 {H} 1)); blocks (hex (0 1 2 3 4 5 6 7) (46 {round(H/DX)} 1) simpleGrading (1 1 1)); edges (); '
      f'boundary (inlet {{type patch; faces ({side if gate else ""});}} atmosphere {{type patch; faces ((3 7 6 2));}} walls {{type wall; faces ((0 4 7 3) (0 1 5 4) {"" if gate else side});}} fb {{type empty; faces ((0 3 2 1) (4 5 6 7));}}); mergePatchPairs ();')
    cut = HOOPS+[(16, 19, -1, .6)]+([(21, 24, -1, .75), (21, 24, 4.5, 16)] if gate else [(21, 24, -1, 11)])
    w('system/topoSetDict', 'dictionary', 'actions ({name keep; type cellSet; action new; source boxToCell; box (-1 -1 -1) (1 1 1);} '+' '.join(f'{{name keep; type cellSet; action delete; source boxToCell; {box(*c)}}}' for c in cut)+');')
    h = AREA/((slug or 23.1)-16.2)
    w('system/setFieldsDict', 'dictionary', 'defaultFieldValues (volScalarFieldValue alpha.rubber 0); regions ('+(f'boxToCell {{ {box(0, slug, 11.1, 11.1+h)} fieldValues (volScalarFieldValue alpha.rubber 1); }}' if slug else '')+');')
    w('system/controlDict', 'dictionary', f'application interFoam; startFrom startTime; startTime 0; stopAt endTime; endTime {end}; deltaT 1e-5; writeControl adjustableRunTime; writeInterval .1; writeFormat ascii; writePrecision 6; timeFormat general; runTimeModifiable no; adjustTimeStep yes; maxCo 0.4; maxAlphaCo 0.4; maxDeltaT 2e-4;')
    w('system/fvSchemes', 'dictionary', 'ddtSchemes{default Euler;} gradSchemes{default Gauss linear;} divSchemes{default none; div(rhoPhi,U) Gauss linearUpwind grad(U); div(phi,alpha) Gauss vanLeer; div(phirb,alpha) Gauss linear; div(((rho*nuEff)*dev2(T(grad(U))))) Gauss linear;} laplacianSchemes{default Gauss linear corrected;} interpolationSchemes{default linear;} snGradSchemes{default corrected;}')
    sv = lambda n, s, t, r: f'{n} {{solver {s}; tolerance {t}; relTol {r};}} '; G = 'PCG; preconditioner DIC'; S = 'smoothSolver; smoother symGaussSeidel'
    w('system/fvSolution', 'dictionary', 'solvers{ "alpha.*" {nAlphaCorr 1; nAlphaSubCycles 1; cAlpha 1; MULESCorr yes; nLimiterIter 3; solver smoothSolver; smoother symGaussSeidel; tolerance 1e-8; relTol 0;} '+sv('"pcorr.*"', G, 1e-6, 0)+sv('p_rgh', G, 1e-9, .02)+sv('p_rghFinal', G, 1e-9, 0)+sv('"U.*"', S, 1e-9, 0)+'} PIMPLE{momentumPredictor yes; nOuterCorrectors 1; nCorrectors 3; nNonOrthogonalCorrectors 0;}')
    w('constant/transportProperties', 'dictionary', f'phases (rubber air); rubber{{transportModel Newtonian; nu {MU/1030}; rho 1030;}} air{{transportModel Newtonian; nu 1.5e-4; rho 1.2;}} sigma 0.03;')
    w('constant/turbulenceProperties', 'dictionary', 'simulationType laminar;'); w('constant/g', 'uniformDimensionedVectorField', 'dimensions [0 1 -2 0 0 0 0]; value (0 -9.81 0);')
    v = AREA/3.75/gate*1e-3 if gate else 0.
    w('0/U', 'volVectorField', f'dimensions [0 1 -1 0 0 0 0]; internalField uniform (0 0 0); boundaryField{{ inlet{{type uniformFixedValue; uniformValue table ((0 ({-v} 0 0)) ({gate or 1} ({-v} 0 0)) ({(gate or 1)+.001} (0 0 0)));}} atmosphere{{type pressureInletOutletVelocity; value uniform (0 0 0);}} walls{{type noSlip;}} fb{{type empty;}} }}')
    w('0/p_rgh', 'volScalarField', 'dimensions [1 -1 -2 0 0 0 0]; internalField uniform 0; boundaryField{ inlet{type fixedFluxPressure; value uniform 0;} atmosphere{type totalPressure; p0 uniform 0;} walls{type fixedFluxPressure; value uniform 0;} fb{type empty;} }')
    w('0/alpha.rubber', 'volScalarField', 'dimensions [0 0 0 0 0 0 0]; internalField uniform 0; boundaryField{ inlet{type fixedValue; value uniform 1;} atmosphere{type inletOutlet; inletValue uniform 0; value uniform 0;} walls{type constantAlphaContactAngle; theta0 60; limit gradient; value uniform 0;} fb{type empty;} }')
def load(d):
    """[(real seconds, rubber fraction on the r, y grid; nan = solid)]"""
    H = float(re.search(r'\(23.1 ([1-9][\d.]*) 0\)', open(d+'/system/blockMeshDict').read())[1]); ny = round(H/DX); x = 16.2+DX*(np.arange(46)+.5); y = DX*(np.arange(ny)+.5)
    X, Y = np.meshgrid(x, y); solid = np.zeros(X.shape, bool)                # cells are numbered along r, then up
    cut = HOOPS+[(16, 19, -1, .6)]+([(21, 24, -1, .75), (21, 24, 4.5, 16)] if 'inlet {type patch; faces ((1' in open(d+'/system/blockMeshDict').read() else [(21, 24, -1, 11)])
    for a, b, c, e in cut: solid |= (X > a) & (X < b) & (Y > c) & (Y < e)
    out = []
    for t in sorted((q for q in os.listdir(d) if re.fullmatch(r'[\d.]+(e-\d+)?', q)), key=float):
        try: m = re.search(r'internalField\s+nonuniform List<scalar>\s*\d+\s*\((.*?)\)', open(f'{d}/{t}/alpha.rubber').read(), re.S)
        except FileNotFoundError: continue
        G = np.full(X.shape, np.nan); v = np.array(m[1].split(), float) if m else 0.
        if m: assert len(v) == (~solid).sum()
        G[~solid] = v; out.append((float(t)*SLOW, G))
    return x, y, out
def trapped(G):
    air = np.nan_to_num(G, nan=1.) < .5; L, _ = label(air); return (np.where(air & ~np.isin(L, list(set(L[-1])-{0})), 1-G, 0)).sum()*DX**2
if __name__ == '__main__':
    D = os.path.abspath(sys.argv[1])
    if sys.argv[2] == 'run':
        ps = []
        for c, k in CASES.items():
            write(f'{D}/{c}', **k); ps.append(subprocess.Popen(f'cd {D}/{c} && (blockMesh && topoSet && subsetMesh -overwrite -patch walls keep && setFields && interFoam) > log 2>&1', shell=True))
        for p in ps: p.wait()
    for c in CASES:
        x, y, o = load(f'{D}/{c}'); print(f'{c:7s}', '  '.join(f'{t:.0f}s: {np.nansum(G[y < 11])*DX**2:.0f}/{trapped(G):.1f}' for t, G in o[::3]), ' (real time: mm2 of rubber below the fill line, of %.0f / air shut in)' % AREA)
