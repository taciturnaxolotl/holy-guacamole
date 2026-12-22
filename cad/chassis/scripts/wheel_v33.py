#!/usr/bin/env python3
"""Ø42 x 12 hub-motor wheel (v3.4h: was 9): MJF PA11 ribbed hub + cast urethane tread (VytaFlex 40 over 8 turns of braided line), plus a 3-part printable mould.
local coords: wheel axis = +z, z=0 is the face that bolts to the motor can (3x M2 on Ø12).
exports ../step/wheel_{hub,tread,bearing}.step and ../../fab/wheel_mould/{wheel_hub,mould_base,mould_ring,mould_lid}.stl
"""
import math, cadquery as cq
W = 12.0; W_T = 11.4; R_T = 21.0; R_H = 18.5; R_RIM_IN = 16.2          # hub width, tread width (0.6 short outboard: 40A leans ~0.7 mm that way at 4000 rpm), tread OD, hub OD (= tread ID), hub rim ID
R_BOSS = 8.0; R_SP0 = 4.2; BOSS_T = 4.0; WEB_T = 9.0; N_SPOKE = 6; SPOKE_W = 1.6   # tall thin ribs: the gyroscopic load reverses every wheel turn and put ~49 MPa into the old 5 flat 3 x 3 spokes at 4000 rpm (~14 now, wheel_sim/)
BORE = 2.1; BC = 6.0; M2 = 1.1; M2_CB_R, M2_CB_D = 1.9, 1.4   # r 1.9: 2.0 was tangent to the boss OD
N_RIB = 12; RIB_W, RIB_H = 1.0, 0.7                         # axial ribs on the hub OD: torque key
GROOVE_W0, GROOVE_W1, GROOVE_D = 2.0, 3.4, 1.2              # circumferential dovetail on the hub OD (0.7 mm undercut per side): holds the tread against spin
BRG_ID, BRG_OD, BRG_W = 8.0, 12.0, 3.5                      # MR128 outboard support bearing on a hub stub
STUB_Z0 = W+0.15; STUB_Z1 = STUB_Z0+BRG_W+0.2; COL_R = 4.6     # column shoulder (Ø9.2) pushes the inner race outward

def cyl(r, z0, z1): return cq.Workplane('XY').circle(r).extrude(z1-z0).translate((0, 0, z0))
# --- hub ---
hub = cyl(R_H, 0, W).cut(cyl(R_RIM_IN, -1, W+1))                                   # rim
hub = hub.union(cyl(R_BOSS, 0, BOSS_T))                                            # boss on the can face
zc = (W-WEB_T)/2*0 + 0.0
for k in range(N_SPOKE):                                                           # ribs, column to rim, flush with the can face; 6 at 60 deg keeps them 30 deg clear of the M2 heads
    sp = cq.Workplane('XY').box(R_RIM_IN+0.3-R_SP0, SPOKE_W, WEB_T).translate(((R_RIM_IN+0.3+R_SP0)/2, 0, WEB_T/2))
    hub = hub.union(sp.rotate((0, 0, 0), (0, 0, 1), 360/N_SPOKE*k))
# dovetail grooves (revolved trapezoids, wider at the bottom = undercut): two on the 12 mm hub, at 1/3 and 2/3 width
for zm in (W/3, 2*W/3):
    groove = cq.Workplane('XZ').polyline([(R_H-GROOVE_D, zm-GROOVE_W1/2), (R_H, zm-GROOVE_W0/2), (R_H+0.6, zm-GROOVE_W0/2), (R_H+0.6, zm+GROOVE_W0/2), (R_H, zm+GROOVE_W0/2), (R_H-GROOVE_D, zm+GROOVE_W1/2)]).close().revolve(360, (0, 0, 0), (0, 1, 0))
    hub = hub.cut(groove)
for k in range(N_RIB):                                                             # axial ribs (urethane flows round them)
    rb = cq.Workplane('XY').box(RIB_H+0.3, RIB_W, W_T).translate((R_H+RIB_H/2-0.15, 0, W_T/2))
    hub = hub.union(rb.rotate((0, 0, 0), (0, 0, 1), 360/N_RIB*k+15))
hub = hub.union(cyl(COL_R, 0, STUB_Z0)).union(cyl(BRG_ID/2, STUB_Z0-0.01, STUB_Z1))   # centre column + bearing stub
hub = hub.cut(cyl(BORE, -1, STUB_Z1+1))
for k in range(3):
    a = math.radians(120*k+90); x, y = BC*math.cos(a), BC*math.sin(a)
    hub = hub.cut(cq.Workplane('XY').center(x, y).circle(M2).extrude(W+2).translate((0, 0, -1)))
    hub = hub.cut(cq.Workplane('XY').center(x, y).circle(M2_CB_R).extrude(W).translate((0, 0, BOSS_T-M2_CB_D)))   # heads recessed in the boss
# --- tread = annulus minus hub (fills the groove and wraps the ribs) ---
tread = cyl(R_T, 0, W_T).cut(cyl(R_H-GROOVE_D-0.01, -1, W+1)).cut(hub)
bearing = cyl(BRG_OD/2, STUB_Z0, STUB_Z0+BRG_W).cut(cyl(BRG_ID/2, STUB_Z0-1, STUB_Z0+BRG_W+1))
# --- mould: base (locates the hub on its bore + seals the rim face), ring (tread OD), lid (seals the other face, pour + vent) ---
MO_R = R_T+5.0; REG = 1.5; MO_CLR = 0.15                     # register depth, FDM slip clearance per side
LID_T, WELL_D = 8.0, 6.0                                      # lid thickness; overflow wells sunk into its top
TAB_R, TAB_ANG = MO_R+5.0, (30, 150, 270)                     # 3 clamp tabs, M3 through-bolts (M3 x 30 + wing nut)
R_POUR = (R_H+R_T)/2
def polar(r, a): return r*math.cos(math.radians(a)), r*math.sin(math.radians(a))
def hole(r, a, rad, z0, z1): x, y = polar(r, a); return cq.Workplane('XY').center(x, y).circle(rad).extrude(z1-z0).translate((0, 0, z0))
def tabs(z0, z1):
    t = None
    for a in TAB_ANG:
        x, y = polar(TAB_R, a)
        k = cq.Workplane('XY').center(x, y).circle(4.5).extrude(z1-z0).translate((0, 0, z0)).union(
            cq.Workplane('XY').box(TAB_R-MO_R+2, 9, z1-z0).translate(((TAB_R+MO_R-2)/2, 0, (z0+z1)/2)).rotate((0, 0, 0), (0, 0, 1), a))
        t = k if t is None else t.union(k)
    return t
def bolts(z0, z1):
    b = None
    for a in TAB_ANG: h = hole(TAB_R, a, 1.7, z0, z1); b = h if b is None else b.union(h)
    return b
base = cyl(MO_R, -3.0, 0).union(cyl(R_RIM_IN-0.3, 0, 0.01)).union(cyl(BORE-0.08, 0, 6.0)).union(tabs(-3.0, 0))
base = base.cut(cq.Workplane('XY').circle(MO_R+MO_CLR).circle(MO_R-REG).extrude(REG).translate((0, 0, -REG)))   # boss r MO_R-REG, the ring skirt drops over it
base = base.cut(bolts(-4, 1))
ring = cyl(MO_R, -REG, W).cut(cyl(R_T, -REG-1, W+1)).cut(cyl(MO_R-REG+MO_CLR, -REG-1, 0))   # counterbore skirt over the base boss
lid = cyl(MO_R+REG, W, W+LID_T).union(tabs(W, W+LID_T)).union(cyl(MO_R+REG, W-REG, W).cut(cyl(MO_R+MO_CLR, W-REG-1, W+1)))   # cap with a skirt over the ring OD
lid = lid.cut(cyl(BRG_ID/2+0.25, W-REG-1, W+LID_T+1)).cut(cyl(COL_R+0.25, W-REG-1, STUB_Z0+0.1))   # bearing stub centres the hub's top end
lid = lid.union(cyl(R_T-0.1, W_T, W+0.01).cut(cyl(R_H+0.15, W_T-1, W+1)))   # step that sets the tread's outboard face back to W_T
lid = lid.cut(bolts(W-1, W+LID_T+1))
lid = lid.cut(hole(R_POUR, 90, 2.0, W_T-1, W+LID_T+1)).cut(hole(R_POUR, 90, 4.0, W+LID_T-WELL_D, W+LID_T+1))   # pour + funnel well
for a in (210, 330):                                                                # vents + overflow wells, spread so no air is trapped
    lid = lid.cut(hole(R_POUR, a, 1.0, W_T-1, W+LID_T+1)).cut(hole(R_POUR, a, 3.0, W+LID_T-WELL_D, W+LID_T+1))
if __name__ == '__main__':
    import os; HERE = os.path.dirname(os.path.abspath(__file__))
    STEP, FAB = os.path.join(HERE, '..', 'step'), os.path.join(HERE, '..', '..', 'fab', 'wheel_mould')
    vh, vt = hub.val().Volume()/1000, tread.val().Volume()/1000
    print(f"hub {vh:.2f} cc -> {vh*1.05:.2f} g PA11 | tread {vt:.2f} cc -> {vt*1.03:.2f} g VytaFlex 40 | wheel {vh*1.05+vt*1.03:.2f} g + 3x M2 screws")
    print('valid', hub.val().isValid(), tread.val().isValid())
    for n, v in (('wheel_hub', hub), ('wheel_tread', tread), ('wheel_bearing', bearing)):
        cq.exporters.export(v, os.path.join(STEP, n+'.step'))
        if n == 'wheel_hub': cq.exporters.export(v, os.path.join(FAB, n+'.stl'), tolerance=0.02, angularTolerance=0.1)
    for n, v in (('mould_base', base), ('mould_ring', ring), ('mould_lid', lid)):
        cq.exporters.export(v, os.path.join(FAB, n+'.stl'), tolerance=0.02, angularTolerance=0.1)
