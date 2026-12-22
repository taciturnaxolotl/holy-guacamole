#!/usr/bin/env python3
"""Ø42 x 12 hub-motor wheel (v3.4h: was 9): MJF PA11 ribbed hub + cast urethane tread (VytaFlex 40 over 8 turns of braided line), plus a printable mould (base, two ring halves, lid).
local coords: wheel axis = +z, z=0 is the face that bolts to the motor can (3x M2 on Ø12).
exports ../step/wheel_{hub,tread,bearing}.step and ../../fab/wheel_mould/{wheel_hub,mould_base,mould_ring_half,mould_lid}.stl
"""
import math, cadquery as cq
W = 12.0; W_T = 11.4; R_T = 21.0; R_H = 18.5; R_RIM_IN = 16.1          # hub width, tread width (0.6 short outboard: 40A leans ~0.7 mm that way at 4000 rpm), tread OD, hub OD (= tread ID), hub rim ID
R_BOSS = 8.0; R_SP0 = 4.2; BOSS_T = 4.0; WEB_T = 9.0; N_SPOKE = 6; SPOKE_W = 1.6   # tall thin ribs: the gyroscopic load reverses every wheel turn and put ~49 MPa into the old 5 flat 3 x 3 spokes at 4000 rpm (~16 now, wheel_sim/)
BORE = 2.1; BC = 6.0; M2 = 1.2; M2_CB_R, M2_CB_D, M2_PAD = 1.9, 1.4, 1.3   # M2_PAD: wall round each screw-head recess, 3 lines of a 0.4 nozzle (it was 0 to 0.1 mm at the boss edge and didn't print)
N_RIB = 12; RIB_W, RIB_H = 1.2, 0.7                         # axial ribs on the hub OD: torque key
CORD_Z = (0.75, 2.0, 3.5, 5.25, 6.75, 8.5, 10.0, 10.9)        # braided line: one notch per turn in every rib top
NOTCH_W, NOTCH_D = 0.5, 0.35; TIE_ANG, TIE_Z, TIE_R = 30, (1.5, 10.2), 0.5   # both line ends go through these holes and are knotted together inside the hub
GROOVE_W0, GROOVE_W1, GROOVE_D, LIP_T = 2.0, 3.4, 1.2, 0.45              # circumferential dovetail on the hub OD (0.7 mm undercut per side): holds the tread against spin. LIP_T: straight lip, one 0.4 line thick, where it used to taper to nothing
BRG_ID, BRG_OD, BRG_W = 8.0, 12.0, 3.5                      # MR128 outboard support bearing on a hub stub
STUB_Z0 = W+0.15; STUB_Z1 = STUB_Z0+BRG_W+0.2; COL_R = 4.6     # column shoulder (Ø9.2) pushes the inner race outward

def cyl(r, z0, z1): return cq.Workplane('XY').circle(r).extrude(z1-z0).translate((0, 0, z0))
# --- hub ---
hub = cyl(R_H, 0, W).cut(cyl(R_RIM_IN, -1, W+1))                                   # rim
hub = hub.union(cyl(R_BOSS, 0, BOSS_T))                                            # boss on the can face
zc = (W-WEB_T)/2*0 + 0.0
for k in range(3):                                                                 # a pad round each M2 head, so its recess keeps a full wall
    a = math.radians(120*k+90); hub = hub.union(cyl(M2_CB_R+M2_PAD, 0, BOSS_T).translate((BC*math.cos(a), BC*math.sin(a), 0)))
for k in range(N_SPOKE):                                                           # ribs, column to rim, flush with the can face; 6 at 60 deg keeps them 30 deg clear of the M2 heads
    sp = cq.Workplane('XY').box(R_RIM_IN+0.3-R_SP0, SPOKE_W, WEB_T).translate(((R_RIM_IN+0.3+R_SP0)/2, 0, WEB_T/2))
    hub = hub.union(sp.rotate((0, 0, 0), (0, 0, 1), 360/N_SPOKE*k))
# dovetail grooves (revolved trapezoids, wider at the bottom = undercut): two on the 12 mm hub, at 1/3 and 2/3 width
for zm in (W/3, 2*W/3):
    groove = cq.Workplane('XZ').polyline([(R_H-GROOVE_D, zm-GROOVE_W1/2), (R_H-LIP_T, zm-GROOVE_W0/2), (R_H+0.6, zm-GROOVE_W0/2), (R_H+0.6, zm+GROOVE_W0/2), (R_H-LIP_T, zm+GROOVE_W0/2), (R_H-GROOVE_D, zm+GROOVE_W1/2)]).close().revolve(360, (0, 0, 0), (0, 1, 0))
    hub = hub.cut(groove)
for k in range(N_RIB):                                                             # axial ribs (urethane flows round them)
    rb = cq.Workplane('XY').box(RIB_H+GROOVE_D+0.1, RIB_W, W_T).translate((R_H+(RIB_H-GROOVE_D-0.1)/2, 0, W_T/2))   # down to the groove floor: they used to cross the grooves as thin free pillars
    hub = hub.union(rb.rotate((0, 0, 0), (0, 0, 1), 360/N_RIB*k+15))
for zc_ in CORD_Z: hub = hub.cut(cyl(R_H+RIB_H+1, zc_-NOTCH_W/2, zc_+NOTCH_W/2).cut(cyl(R_H+RIB_H-NOTCH_D, -1, W+1)))
for zc_ in TIE_Z: hub = hub.cut(cq.Workplane('YZ').center(0, zc_).circle(TIE_R).extrude(6).translate((R_RIM_IN-2, 0, 0)).rotate((0, 0, 0), (0, 0, 1), TIE_ANG))
hub = hub.union(cyl(COL_R, 0, STUB_Z0)).union(cyl(BRG_ID/2, STUB_Z0-0.01, STUB_Z1))   # centre column + bearing stub
hub = hub.cut(cyl(BORE, -1, STUB_Z1+1))
for k in range(3):
    a = math.radians(120*k+90); x, y = BC*math.cos(a), BC*math.sin(a)
    hub = hub.cut(cq.Workplane('XY').center(x, y).circle(M2).extrude(W+2).translate((0, 0, -1)))
    hub = hub.cut(cq.Workplane('XY').center(x, y).circle(M2_CB_R).extrude(W).translate((0, 0, BOSS_T-M2_CB_D)))   # heads recessed in the boss
# --- tread = annulus minus hub (fills the groove and wraps the ribs) ---
tread = cyl(R_T, 0, W_T).cut(cyl(R_H-GROOVE_D-0.01, -1, W+1)).cut(hub)
bearing = cyl(BRG_OD/2, STUB_Z0, STUB_Z0+BRG_W).cut(cyl(BRG_ID/2, STUB_Z0-1, STUB_Z0+BRG_W+1))
# --- mould: base (locates the hub on its bore, sits flat on the bench), 2 identical ring halves (tread OD, bolted together), lid (pour slot + vents) ---
MO_R = R_T+5.0; REG = 1.5; MO_CLR = 0.15                     # register depth, FDM slip clearance per side
BASE_T, LID_T, TAB_T = 4.4, 8.0, 4.0                          # M3 x 20 from the lid tab ends inside the base's nut traps
RING_H = W-0.1                                                # 0.1 short, so the lid always clamps the hub rim (that is the seal that matters)
TAB_R, TAB_ANG = MO_R+5.0, (30, 150, 270)
NUT_R, NUT_D = 5.8/2/math.cos(math.pi/6), 2.6                 # M3 nut trap, 5.8 AF
FL_X, FL_T, FL_H = 36.0, 5.0, 9.5                             # split flanges: reach, thickness per half, height. M3 x 10 at r 31
R_POUR = (R_H+0.15+R_T-0.1)/2; GAP_W = 2.0                    # sprue openings stay inside the tread's own width, clear of the hub rim
POUR_ANG, VENT_ANG = 90, (30, 150, 210, 270, 330)
def polar(r, a): return r*math.cos(math.radians(a)), r*math.sin(math.radians(a))
def hole(r, a, rad, z0, z1): x, y = polar(r, a); return cq.Workplane('XY').center(x, y).circle(rad).extrude(z1-z0).translate((0, 0, z0))
def tabs(z0, z1):
    t = None
    for a in TAB_ANG:
        x, y = polar(TAB_R, a)
        k = cq.Workplane('XY').center(x, y).circle(5.0).extrude(z1-z0).translate((0, 0, z0)).union(
            cq.Workplane('XY').box(TAB_R-MO_R+2, 10, z1-z0).translate(((TAB_R+MO_R-2)/2, 0, (z0+z1)/2)).rotate((0, 0, 0), (0, 0, 1), a))
        t = k if t is None else t.union(k)
    return t
def bolts(z0, z1):
    b = None
    for a in TAB_ANG: h = hole(TAB_R, a, 1.7, z0, z1); b = h if b is None else b.union(h)
    return b
def pry(z0, z1, r0):                                          # screwdriver slots, 8 wide, on both sides of the split
    q = None
    for a in (60, 240): k = cq.Workplane('XY').box(8, 8, z1-z0).translate((r0+4, 0, (z0+z1)/2)).rotate((0, 0, 0), (0, 0, 1), a); q = k if q is None else q.union(k)
    return q
base = cyl(MO_R, -BASE_T, 0).union(cyl(BORE-0.08, -1, 5.0)).union(cyl(BORE-0.08, 5.0, 6.5).faces('>Z').chamfer(0.8)).union(tabs(-BASE_T, 0))
base = base.cut(cq.Workplane('XY').circle(MO_R+MO_CLR).circle(MO_R-REG).extrude(REG).translate((0, 0, -REG)))   # boss r MO_R-REG, the ring skirt drops over it
base = base.cut(bolts(-BASE_T-1, 1))
for a in TAB_ANG: base = base.cut(cq.Workplane('XY').polygon(6, 2*NUT_R).extrude(NUT_D+1).translate((TAB_R, 0, -BASE_T-1)).rotate((0, 0, 0), (0, 0, 1), a))
base = base.cut(pry(-REG-1.2, 0.0, MO_R-2.5).cut(cyl(MO_R-REG-0.8, -9, 9)))
ring = cyl(MO_R, -REG, RING_H).union(cq.Workplane('XY').box(2*FL_X, 2*FL_T, FL_H).translate((0, 0, FL_H/2)))
for sx in (1, -1): ring = ring.union(cq.Workplane('XY').box(FL_X-28.0, 2*FL_T, RING_H).translate((sx*(FL_X+28.0)/2, 0, RING_H/2)))   # flanges reach the top face outside the lid's skirt, so a half prints top face down without support
ring = ring.cut(cyl(R_T, -REG-1, W+1)).cut(cyl(MO_R-REG+MO_CLR, -REG-1, 0))   # counterbore skirt over the base boss
ring_half = ring.cut(cq.Workplane('XY').box(200, 100, 100).translate((0, -50, 0)))
for x in (31.0, -31.0): ring_half = ring_half.cut(cq.Workplane('XZ').center(x, FL_H/2).circle(1.7).extrude(-20))
ring_half = ring_half.cut(cq.Workplane('XZ').center(-31.0, FL_H/2).polygon(6, 2*NUT_R).extrude(-10).translate((0, FL_T-NUT_D, 0)))   # nut on one side, head on the other: both halves are the same part
ring_b = ring_half.rotate((0, 0, 0), (0, 0, 1), 180)
lid = cyl(MO_R+REG, W, W+LID_T).union(tabs(W, W+LID_T)).union(cyl(MO_R+REG, W-REG, W).cut(cyl(MO_R+MO_CLR, W-REG-1, W+1)))   # cap with a skirt over the ring OD
lid = lid.cut(cyl(BRG_ID/2+0.25, W-REG-1, W+LID_T+1)).cut(cyl(COL_R+0.25, W-REG-1, STUB_Z0+0.1))   # bearing stub centres the hub's top end
lid = lid.union(cyl(R_T-0.1, W_T, W+0.01).cut(cyl(R_H+0.15, W_T-1, W+1)))   # step that sets the tread's outboard face back to W_T
for a in TAB_ANG: lid = lid.cut(hole(TAB_R, a, 3.2, W+TAB_T, W+LID_T+1))   # recessed bolt heads: the tabs run to the top face so the lid prints flipped without support
lid = lid.cut(bolts(W-1, W+LID_T+1)).cut(pry(W-REG-0.5, W, MO_R-1.0))
for a in range(POUR_ANG-16, POUR_ANG+17, 4): lid = lid.cut(cq.Workplane('XY').box(3.4, 2.4, W-W_T).translate((R_POUR, 0, (W+W_T)/2)).rotate((0, 0, 0), (0, 0, 1), a))   # clear the step's full width under the openings (no slivers)
for a in VENT_ANG: lid = lid.cut(cq.Workplane('XY').box(3.4, 3.4, W-W_T).translate((R_POUR, 0, (W+W_T)/2)).rotate((0, 0, 0), (0, 0, 1), a))
for da in range(-14, 15, 2): lid = lid.cut(hole(R_POUR, POUR_ANG+da, GAP_W/2, W_T-1, W+LID_T+1))   # 2 x 11.6 curved pour slot
x, y = polar(R_POUR-1.5, POUR_ANG)
lid = lid.cut(cq.Workplane('XY').center(x, y).circle(8.0).workplane(offset=-(LID_T-2.5)).circle(5.0).loft().translate((0, 0, W+LID_T)))   # funnel, about 0.7 cc
for a in VENT_ANG: lid = lid.cut(hole(R_POUR, a, GAP_W/2, W_T-1, W+LID_T+1)).cut(hole(R_POUR, a, 3.0, W+2.5, W+LID_T+1))   # vents + overflow wells
if __name__ == '__main__':
    import os; HERE = os.path.dirname(os.path.abspath(__file__))
    STEP, FAB = os.path.join(HERE, '..', 'step'), os.path.join(HERE, '..', '..', 'fab', 'wheel_mould')
    vh, vt = hub.val().Volume()/1000, tread.val().Volume()/1000
    print(f"hub {vh:.2f} cc -> {vh*1.05:.2f} g PA11 | tread {vt:.2f} cc -> {vt*1.03:.2f} g VytaFlex 40 | wheel {vh*1.05+vt*1.03:.2f} g + 3x M2 screws")
    print('valid', hub.val().isValid(), tread.val().isValid())
    for n, v in (('wheel_hub', hub), ('wheel_tread', tread), ('wheel_bearing', bearing)):
        cq.exporters.export(v, os.path.join(STEP, n+'.step'))
        if n == 'wheel_hub': cq.exporters.export(v, os.path.join(FAB, n+'.stl'), tolerance=0.02, angularTolerance=0.1)
    for n, v in (('mould_base', base), ('mould_ring_half', ring_half), ('mould_lid', lid)):
        cq.exporters.export(v, os.path.join(FAB, n+'.stl'), tolerance=0.02, angularTolerance=0.1)
