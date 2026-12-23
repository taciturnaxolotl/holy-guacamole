#!/usr/bin/env python3
"""Ø42 x 12 hub-motor wheel: MJF PA11 hub with three printed hoops standing off its rim + cast urethane tread (VytaFlex 40, 4.8 mm thick, no line), plus an open-top printed mould (cup, cap) and a push-out stand.
local coords: wheel axis = +z, z=0 is the face that bolts to the motor can (3x M2 on Ø12).
exports ../../parts/wheel/{hub,tread,bearing}.step and ../../parts/wheel/mould/mould_{cup,cap,washer,stand}.step
"""
import math, cadquery as cq
W = 12.0; R_T = 21.0; R_H = 16.2; R_RIM_IN = 14.9          # hub width, tread OD, hub floor (= tread ID), hub rim ID
R_BOSS = 8.0; R_SP0 = 4.2; BOSS_T = 4.0; WEB_T = 9.0; N_SPOKE = 6; SPOKE_W = 1.6   # tall thin ribs: the gyroscopic load reverses every wheel turn
BORE = 2.1; BC = 6.0; M2 = 1.2; M2_CB_R, M2_CB_D, M2_PAD = 1.9, 1.4, 1.3   # M2_PAD: wall round each screw-head recess, 3 lines of a 0.4 nozzle
R_HP0, R_HP1, HP_W, HP_Z, HP_C = 17.6, 19.0, 1.4, (1.0, 4.1, 7.3), 0.3    # hoops: 1.4 square, 1.4 clear under them, 1.7 to 1.8 between. The rubber flows round and under, so it can't leave without breaking one
FL_Z, FL_E, FL_R = 10.4, 11.0, 17.2                         # outboard flange: full OD from FL_Z to FL_E, then a cone down to FL_R at W. It takes the outboard push, and the cone centres the hub in the mould
Z_EDGE = 10.3                                                # the tread's outboard face carries the cone on, FL_E at the flange to Z_EDGE at Ø42: the frame has a 1 mm lip at the top and bottom of each well that comes to 11.1 there, and the rubber leans about 0.4 at 4000 rpm
N_POST, POST_W = 12, 2.0                                    # posts carry the hoops and the drive torque
BRG_ID, BRG_OD, BRG_W = 8.0, 12.0, 3.5                      # MR128 outboard support bearing on a hub stub
STUB_Z0 = W+0.15; STUB_Z1 = STUB_Z0+BRG_W+0.2; COL_R = 4.6     # column shoulder (Ø9.2) pushes the inner race outward

def cyl(r, z0, z1): return cq.Workplane('XY').circle(r).extrude(z1-z0).translate((0, 0, z0))
def rev(pts): return cq.Workplane('XZ').polyline(pts).close().revolve(360, (0, 0, 0), (0, 1, 0))   # (r, z) section
# --- hub ---
hub = cyl(R_H, 0, W).cut(cyl(R_RIM_IN, -1, W+1))                                   # rim
hub = hub.union(cyl(R_BOSS, 0, BOSS_T))                                            # boss on the can face
for k in range(3):                                                                 # a pad round each M2 head, so its recess keeps a full wall
    a = math.radians(120*k+90); hub = hub.union(cyl(M2_CB_R+M2_PAD, 0, BOSS_T).translate((BC*math.cos(a), BC*math.sin(a), 0)))
for k in range(N_SPOKE):                                                           # ribs, column to rim, flush with the can face; 6 at 60 deg keeps them 30 deg clear of the M2 heads
    sp = cq.Workplane('XY').box(R_RIM_IN+0.3-R_SP0, SPOKE_W, WEB_T).translate(((R_RIM_IN+0.3+R_SP0)/2, 0, WEB_T/2))
    hub = hub.union(sp.rotate((0, 0, 0), (0, 0, 1), 360/N_SPOKE*k))
hub = hub.union(rev([(R_H-0.2, FL_Z), (R_HP1, FL_Z), (R_HP1, FL_E), (FL_R, W), (R_H-0.2, W)]))                # outboard flange
for k in range(N_POST):                                                            # posts, down to the can face so the hub prints on it without support; every other one sits on a rib
    po = cq.Workplane('XY').box(R_HP0+0.7-R_H+0.2, POST_W, FL_Z+0.2).translate(((R_HP0+0.7+R_H-0.2)/2, 0, (FL_Z+0.2)/2))
    hub = hub.union(po.rotate((0, 0, 0), (0, 0, 1), 360/N_POST*k))
c = HP_C
for z in HP_Z: hub = hub.union(rev([(R_HP0+c, z), (R_HP1-c, z), (R_HP1, z+c), (R_HP1, z+HP_W-c), (R_HP1-c, z+HP_W), (R_HP0+c, z+HP_W), (R_HP0, z+HP_W-c), (R_HP0, z+c)]))   # corners off, so bubbles slide past
hub = hub.union(cyl(COL_R, 0, STUB_Z0)).union(cyl(BRG_ID/2, STUB_Z0-0.01, STUB_Z1))   # centre column + bearing stub
hub = hub.cut(cyl(BORE, -1, STUB_Z1+1))
for k in range(3):
    a = math.radians(120*k+90); x, y = BC*math.cos(a), BC*math.sin(a)
    hub = hub.cut(cq.Workplane('XY').center(x, y).circle(M2).extrude(W+2).translate((0, 0, -1)))
    hub = hub.cut(cq.Workplane('XY').center(x, y).circle(M2_CB_R).extrude(W).translate((0, 0, BOSS_T-M2_CB_D)))   # heads recessed in the boss
# --- tread = everything between the hub and the mould bore ---
TAPER = math.tan(math.radians(1.0))                          # mould draft: Ø42 at the can face, Ø41.6 outboard
bore = lambda z: R_T-TAPER*z
tread = rev([(R_H-0.01, 0), (bore(0), 0), (bore(Z_EDGE), Z_EDGE), (R_HP1, FL_E), (R_H-0.01, FL_E)]).cut(hub).cut(cyl(R_H, -1, W+1))
bearing = cyl(BRG_OD/2, STUB_Z0, STUB_Z0+BRG_W).cut(cyl(BRG_ID/2, STUB_Z0-1, STUB_Z0+BRG_W+1))
# --- mould, used can face up (so -z is up): cup (one piece, open top), cap (keeps rubber out of the hub), one M3 x 25 or x 30 through the lot, on a printed washer, stand (pushes on the hub's stub) ---
CUP_R = R_T+5.5; COLLAR = 7.0; STEP = 2.0                     # collar above the fill line; the bore flares by STEP there, and the flare marks where to stop
F_STUB = STUB_Z1+0.25; F_SEAT = F_STUB+2.4; CUP_Z1 = F_SEAT+5.0  # floor of the stub pocket, washer seat, underside
HOLE_R = 3.5                                                 # bigger than the stand's post; the printed washer covers it
cup = cyl(CUP_R, -COLLAR, CUP_Z1).cut(rev([(0, -COLLAR-1), (R_T+STEP, -COLLAR-1), (R_T+STEP, -STEP), (R_T, 0), (bore(Z_EDGE), Z_EDGE), (R_HP1, FL_E), (FL_R, W), (0, W)]))
cup = cup.cut(cyl(COL_R+0.2, W-1, STUB_Z0+0.1)).cut(cyl(BRG_ID/2+0.15, W, F_STUB))   # room for the column and stub
cup = cup.cut(cyl(HOLE_R, W, CUP_Z1+1)).cut(cyl(6.5, F_SEAT, CUP_Z1+1))
CAP_H = 7.0; CAP_RELIEF = 0.4; PLUG_H = 2.5                   # only the rim band touches the hub, so a proud boss or rib can't hold the seal open
PLUG_R0, PLUG_R1, PLUG_TIP = 10.0, 14.6, 14.2                # six plugs drop between the hub's ribs, inside its rim: they centre the cap, not the bolt
cap = rev([(0, -CAP_RELIEF), (R_RIM_IN, -CAP_RELIEF), (R_RIM_IN, 0), (R_H, 0), (R_H-0.6, -CAP_H), (0, -CAP_H)])
plug = rev([(PLUG_R0, -CAP_RELIEF-0.1), (PLUG_R1, -CAP_RELIEF-0.1), (PLUG_R1, 0.3), (PLUG_TIP, PLUG_H), (PLUG_R0, PLUG_H)])
for k in range(N_SPOKE//2): plug = plug.cut(cq.Workplane('XY').box(60, SPOKE_W+1.0, 20).rotate((0, 0, 0), (0, 0, 1), 360/N_SPOKE*k))
NUT_Z = 2.0                                                  # nut seat this far above the hub: an M3 x 25 still fills the nut, an M3 x 30 fits too
cap = cap.union(plug).cut(cyl(1.7, -9, 9)).cut(cq.Workplane('XY').polygon(6, 5.7/math.cos(math.pi/6)).extrude(CAP_H+1-NUT_Z).translate((0, 0, -CAP_H-1)))   # M3 nut trap (5.5 AF): tighten from below with one hex key
WASH_T = 1.8                                                 # printed washer: a standard M3 washer is Ø7 and would drop through the cup's hole. With an M3 head it stays inside the 5 mm pocket
washer = cyl(6.2, F_SEAT, F_SEAT+WASH_T).union(cyl(HOLE_R-0.2, F_SEAT-2.0, F_SEAT+0.1)).cut(cyl(1.7, 0, 40))
POST_H = CUP_Z1-STUB_Z1+W+1.4                               # lifts the wheel 2 mm clear of the bore's straight part
stand = cyl(CUP_R, 0, 4.0).union(cyl(6.0, 3.9, 4.0+4.6)).union(cyl(HOLE_R-0.3, 4.0, 4.0+POST_H).faces('>Z').chamfer(0.4))
if __name__ == '__main__':
    import os; HERE = os.path.dirname(os.path.abspath(__file__))
    OUT = os.path.join(HERE, '..', '..', 'parts', 'wheel')
    vh, vt = hub.val().Volume()/1000, tread.val().Volume()/1000
    print(f"hub {vh:.2f} cc -> {vh*1.05:.2f} g PA11 | tread {vt:.2f} cc -> {vt*1.03:.2f} g VytaFlex 40 | wheel {vh*1.05+vt*1.03:.2f} g + 3x M2 screws")
    print('valid', *[p.val().isValid() and p.solids().size() == 1 for p in (hub, tread, cup, cap, washer, stand)])
    for n, v in (('hub', hub), ('tread', tread), ('bearing', bearing)):
        cq.exporters.export(v, os.path.join(OUT, n+'.step'))
    for n, v in (('mould_cup', cup), ('mould_cap', cap), ('mould_washer', washer), ('mould_stand', stand)):
        cq.exporters.export(v, os.path.join(OUT, 'mould', n+'.step'))
