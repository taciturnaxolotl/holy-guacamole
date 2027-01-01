#!/usr/bin/env python3
"""Ø42 x 12 hub-motor wheel: MJF PA11 hub with three printed hoops standing off its rim + cast urethane tread (VytaFlex 40, 4.8 mm thick, no line), plus an open-top printed mould for two wheels (a block in two identical halves with a shared pour basin, caps, washers).
local coords: wheel axis = +z, z=0 is the inboard face of the rim and tread. The hub reaches a little further in, to the motor's bell (3x M2x8 on Ø12): the bell has a raised boss round the shaft, which goes into a recess in the hub.
exports ../../parts/wheel/{hub,tread,bearing}.step and ../../parts/wheel/mould/mould_{half,cap,washer}.step
"""
import math, cadquery as cq
W = 12.0; R_T = 21.0; R_H = 16.2; R_RIM_IN = 14.9          # hub width, tread OD, hub floor (= tread ID), hub rim ID
R_BOSS = 8.0; R_SP0 = 4.2; WEB_T = 9.0; N_SPOKE = 6; SPOKE_W = 1.6   # tall thin ribs: the gyroscopic load reverses every wheel turn
MOTOR_L = 23.5                                               # the real motor, mounting plate to the bell's flat face (kieran, 2027-01-01). The vendor STEP and the shop say 21.4, and a hub sized to them stood the wheel too far out for the frame. This one number sets the hub's length
BELL_H = 51.25-26.0-MOTOR_L                                  # how far the hub reaches past z=0 to the bell. It puts the wheel 0.2 inboard of its place in the CAD, the middle of the bearing seat's 0.4 mm of play
REC_R, REC_D = 4.65, 4.8                                     # the bell's raised boss is Ø8.92 x 4.0 in the vendor STEP and 4.31 tall by the shop's lengths: it goes into a recess deeper than itself, so the hub lands on the bell's flat face and the boss centres it
BOSS_T = 5.2-BELL_H+1.4   # M2 x 8 under 5.2 of hub goes 2.8 into the bell, which is 3 thick there
W_RIM = 11.4                                                 # the rim and flange stop here, short of W, so a knocked motor has room before the hub meets the well's end wall. Only the column reaches the bearing; what is left of the cone still seats the hub in the mould
BORE = 2.1; BC = 6.0; M2 = 1.2; M2_CB_R, M2_CB_D, M2_PAD = 1.9, 1.4, 1.3   # M2_PAD: wall round each screw-head recess, 3 lines of a 0.4 nozzle
R_HP0, R_HP1, HP_W, HP_Z, HP_C = 17.6, 19.0, 1.4, (1.0, 4.1, 7.3), 0.3    # hoops: 1.4 square, 1.4 clear under them, 1.7 to 1.8 between. The rubber flows round and under, so it can't leave without breaking one
FL_Z, FL_E, FL_R = 10.4, 11.0, 17.2                         # outboard flange: full OD from FL_Z to FL_E, then a cone down to FL_R at W. It takes the outboard push, and the cone centres the hub in the mould
Z_EDGE = 10.3                                                # the tread's outboard face carries the cone on, FL_E at the flange to Z_EDGE at Ø42: the frame has a 1 mm lip at the top and bottom of each well that comes to 11.1 there, and the rubber leans about 0.4 at 4000 rpm
N_POST, POST_W = 18, 2.0                                    # posts carry the hoops and the drive torque. 18 rather than 12 halves the hoops' stress at speed and leaves only 4.4 mm to bridge (hoop_fea.py)
BRG_ID, BRG_OD, BRG_W = 8.0, 12.0, 3.5                      # MR128 outboard support bearing on a hub stub
STUB_Z0 = W+0.15; STUB_Z1 = STUB_Z0+BRG_W+0.2; COL_R = 4.6     # column shoulder (Ø9.2) pushes the inner race outward

def cyl(r, z0, z1): return cq.Workplane('XY').circle(r).extrude(z1-z0).translate((0, 0, z0))
def rev(pts): return cq.Workplane('XZ').polyline(pts).close().revolve(360, (0, 0, 0), (0, 1, 0))   # (r, z) section
# --- hub ---
hub = cyl(R_H, 0, W).cut(cyl(R_RIM_IN, -1, W+1))                                   # rim
hub = hub.union(cyl(R_BOSS, -BELL_H, BOSS_T))                                      # boss, down to the bell's face
for k in range(3):                                                                 # a pad round each M2 head, so its recess keeps a full wall
    a = math.radians(120*k+90); hub = hub.union(cyl(M2_CB_R+M2_PAD, -BELL_H, BOSS_T).translate((BC*math.cos(a), BC*math.sin(a), 0)))
for k in range(N_SPOKE):                                                           # ribs, column to rim, flush with the can face; 6 at 60 deg keeps them 30 deg clear of the M2 heads
    sp = cq.Workplane('XY').box(R_RIM_IN+0.3-R_SP0, SPOKE_W, WEB_T).translate(((R_RIM_IN+0.3+R_SP0)/2, 0, WEB_T/2))
    hub = hub.union(sp.rotate((0, 0, 0), (0, 0, 1), 360/N_SPOKE*k))
hub = hub.union(rev([(R_H-0.2, FL_Z), (R_HP1, FL_Z), (R_HP1, FL_E), (FL_R, W), (R_H-0.2, W)]))                # outboard flange
for k in range(N_POST):                                                            # posts, down to the can face so the hub prints on it without support; every third one sits on a rib
    po = cq.Workplane('XY').box(R_HP0+0.7-R_H+0.2, POST_W, FL_Z+0.2).translate(((R_HP0+0.7+R_H-0.2)/2, 0, (FL_Z+0.2)/2))
    hub = hub.union(po.rotate((0, 0, 0), (0, 0, 1), 360/N_POST*k))
c = HP_C
for z in HP_Z: hub = hub.union(rev([(R_HP0+c, z), (R_HP1-c, z), (R_HP1, z+c), (R_HP1, z+HP_W-c), (R_HP1-c, z+HP_W), (R_HP0+c, z+HP_W), (R_HP0, z+HP_W-c), (R_HP0, z+c)]))   # corners off, so bubbles slide past
hub = hub.union(cyl(COL_R, 0, STUB_Z0)).union(cyl(BRG_ID/2, STUB_Z0-0.01, STUB_Z1))   # centre column + bearing stub
hub = hub.cut(cyl(30, W_RIM, W+5).cut(cyl(COL_R, 0, 40)))
hub = hub.cut(cyl(BORE, -BELL_H-1, STUB_Z1+1)).cut(cyl(REC_R, -BELL_H-1, REC_D-BELL_H))
for k in range(3):
    a = math.radians(120*k+90); x, y = BC*math.cos(a), BC*math.sin(a)
    hub = hub.cut(cq.Workplane('XY').center(x, y).circle(M2).extrude(W+BELL_H+2).translate((0, 0, -BELL_H-1)))
    hub = hub.cut(cq.Workplane('XY').box(BC, 2.0, REC_D+1).translate((BC/2, 0, REC_D/2-BELL_H-0.5)).rotate((0, 0, 0), (0, 0, 1), 120*k+90))   # open the screw hole into the recess: the wall between them would be 0.15
    hub = hub.cut(cq.Workplane('XY').center(x, y).circle(M2_CB_R).extrude(W).translate((0, 0, BOSS_T-M2_CB_D)))   # heads recessed in the boss
# --- tread = everything between the hub and the mould bore ---
TAPER = math.tan(math.radians(1.0))                          # mould draft: Ø42 at the can face, Ø41.6 outboard
bore = lambda z: R_T-TAPER*z
tread = rev([(R_H-0.01, 0), (bore(0), 0), (bore(Z_EDGE), Z_EDGE), (R_HP1, FL_E), (R_H-0.01, FL_E)]).cut(hub).cut(cyl(R_H, -1, W+1))
bearing = cyl(BRG_OD/2, STUB_Z0, STUB_Z0+BRG_W).cut(cyl(BRG_ID/2, STUB_Z0-1, STUB_Z0+BRG_W+1))
# --- mould for two wheels, used can face up (so -z is up): a block split down the middle into two identical halves, a cap per wheel (keeps rubber out of the hub), one M3 x 30 per wheel through the lot, on a printed washer ---
# Rubber goes in the basin between the wheels, runs through a gate low on each tread and rises, so air leaves upward. The cavities are open at the top all round.
# Split because the first wheel stuck in a one-piece cup. Both halves are the same part, turned 180 deg about the basin.
CUP_R = R_T+6.0; COLLAR = 25.0; STEP = 2.0                    # the walls round the wheels stand as high as the basin, so rubber finds its level inside the block and can't run over. The bore flares by STEP above the tread
F_STUB = STUB_Z1+0.25; F_SEAT = F_STUB+2.4; CUP_Z1 = F_SEAT+5.0  # floor of the stub pocket, washer seat, underside
HOLE_R = 3.5                                                 # the printed washer covers it
CX = 34.0                                                    # wheel axes at x = +-CX
cav = rev([(0, -COLLAR-1), (R_T+STEP, -COLLAR-1), (R_T+STEP, -STEP), (R_T, 0), (bore(Z_EDGE), Z_EDGE), (R_HP1, FL_E), (FL_R, W), (0, W)])
cav = cav.union(cyl(COL_R+0.2, W-1, STUB_Z0+0.1)).union(cyl(BRG_ID/2+0.15, W-1, F_STUB)).union(cyl(HOLE_R, W-1, CUP_Z1+1)).union(cyl(6.5, F_SEAT, CUP_Z1+1))   # room for the column and stub, bolt hole, washer pocket
BAS_FILL, BAS_Z, BAS_X, BAS_Y = 21.5, Z_EDGE, 8.5, 22.0      # fill mark this far above the tread, basin floor, half sizes. One pour to the mark is enough for both treads
def slab(x, y, z0, z1): return cq.Workplane('XY').box(2*x, 2*y, z1-z0).translate((0, 0, (z0+z1)/2))
def rbox(x, y, z0, z1): return cq.Workplane('XY').box(2*x, 2*y, z1-z0).edges('|Z').fillet(2.5).translate((0, 0, (z0+z1)/2))
basin = rbox(5.0, 8.0, -4.0, BAS_Z).union(cq.Workplane('XY', origin=(0, 0, -2.0)).rect(10, 16).workplane(offset=-8.0).rect(2*BAS_X, 2*BAS_Y).loft()).union(cq.Workplane('XY').box(2*BAS_X, 2*BAS_Y, COLLAR-9.99+1).translate((0, 0, -(COLLAR+1+9.99)/2)))
basin = basin.union(slab(BAS_X+0.5, BAS_Y+0.5, -BAS_FILL-0.8, -BAS_FILL))   # the fill mark, a groove all round
GATE_W, GATE_Z = 8.0, 6.45                                   # gate: this wide, from here down to the tread's corner. Small on purpose: it meters a full basin slowly enough that the near side can't overflow (fill_time.py). Roof slopes up to the split at 45 deg, so it prints open and pulls out sideways
gate = cq.Workplane('YZ').polyline([(-GATE_W/2, BAS_Z), (GATE_W/2, BAS_Z), (GATE_W/2, BAS_Z-0.6), (0.75, GATE_Z), (-0.75, GATE_Z), (-GATE_W/2, BAS_Z-0.6)]).close().extrude(2*(CX-R_T+0.6)).translate((-(CX-R_T+0.6), 0, 0))
CAP_H = 11.0; CAP_RELIEF = 0.4; PLUG_H = 2.5; CAP_POCK = 9.7; CAP_BOSS = 4.0   # CAP_BOSS: the pocket still takes the older hubs, whose boss stood 4 mm above the rim.  CAP_POCK: room for the hub's boss, which stands BELL_H above the rim                   # only the rim band touches the hub, so a proud boss or rib can't hold the seal open
PLUG_R0, PLUG_R1, PLUG_TIP = 10.0, 14.6, 14.2                # six plugs drop between the hub's ribs, inside its rim: they centre the cap, not the bolt
LID_GAP, LID_R = 0.25, 22.5                                  # the cap is also a lid on the tread, so extra rubber can't spread over the wheel. Air leaves through LID_GAP, all round the lid's edge along the flare; rubber that follows makes a thin fin there
_e = lambda z: R_T-z-LID_GAP*math.sqrt(2)                    # the lid's edge, parallel to the flare
cap = rev([(0, -CAP_RELIEF), (R_RIM_IN, -CAP_RELIEF), (R_RIM_IN, 0), (R_H, 0), (R_H, -0.1), (_e(-0.25), -0.25), (LID_R, R_T-LID_GAP*math.sqrt(2)-LID_R), (LID_R, -2.3), (15.0, -2.3-(LID_R-15.0)), (15.0, -CAP_H), (0, -CAP_H)])   # underside rises 0.15 toward the edge, so air runs out to the gap; the 45 deg back prints without support and leaves a gutter
plug = rev([(PLUG_R0, -CAP_RELIEF-0.1), (PLUG_R1, -CAP_RELIEF-0.1), (PLUG_R1, 0.3), (PLUG_TIP, PLUG_H), (PLUG_R0, PLUG_H)])
for k in range(N_SPOKE//2): plug = plug.cut(cq.Workplane('XY').box(60, SPOKE_W+1.0, 20).rotate((0, 0, 0), (0, 0, 1), 360/N_SPOKE*k))
NUT_Z = CAP_BOSS+CAP_RELIEF+2.0                                # nut seat this far above the rim: takes an M3 x 30
cap = cap.union(plug).cut(cyl(CAP_POCK, -CAP_BOSS-CAP_RELIEF, 9)).cut(cyl(1.7, -CAP_H-1, 9)).cut(cq.Workplane('XY').polygon(6, 5.7/math.cos(math.pi/6)).extrude(CAP_H+1-NUT_Z).translate((0, 0, -CAP_H-1)))   # M3 nut trap (5.5 AF): tighten from below with one hex key
WASH_T = 1.8                                                 # printed washer: a standard M3 washer is Ø7 and would drop through the cup's hole. With an M3 head it stays inside the 5 mm pocket
washer = cyl(6.2, F_SEAT, F_SEAT+WASH_T).union(cyl(HOLE_R-0.2, F_SEAT-2.0, F_SEAT+0.1)).cut(cyl(1.7, 0, 40))
EAR_X, EAR_T, BOLT_X = CX+37.5, 10.0, CX+32.0                # ears at both ends, the full height of the block
Z_CLAMP, Z_JACK, Z_PIN = (-15.0, 13.0), -1.0, 6.0            # clamp screws above and below the rubber, so the seam can't hinge open at the top. The jack screw and the locating pin sit between them
Z_MID = 18.0                                                 # a fifth clamp under the basin
PIN_R, PIN_D = 1.0, 5.0                                      # locating pins: bits of 1.75 filament, so the split faces have nothing sticking out and can be sanded flat
EDGE = 0.6                                                   # chamfer along the bed edge of the split face, so a first-layer lip can't hold the seam open
PRY_X, PRY_Z, PRY_T = CX+28.5, -19.6, 1.5                    # pry slot at the top of each ear: from here out, down to here, this deep in each half (3 wide closed)
NUT_AF = 5.7                                                 # as the cap's nut trap
def ycyl(r, x, z, y0, y1): return cq.Workplane('XZ', origin=(x, y0, z)).circle(r).extrude(-(y1-y0))
def ynut(x, z, y0, y1): return cq.Workplane('XZ', origin=(x, y0, z)).transformed(rotate=(0, 0, 90)).polygon(6, NUT_AF/math.cos(math.pi/6)).extrude(-(y1-y0))   # a corner points up, so it prints without a bridge
block = slab(EAR_X, EAR_T, -COLLAR, CUP_Z1).edges('|Z').chamfer(1.5).union(slab(CX-8, BAS_Y+3.5, -COLLAR, CUP_Z1))
for x in (CX, -CX): block = block.union(cyl(CUP_R, -COLLAR, CUP_Z1).translate((x, 0, 0)))
for x in (CX, -CX): block = block.cut(cav.translate((x, 0, 0)))
half = block.cut(basin).cut(gate).intersect(cq.Workplane('XY').box(200, 60, 100).translate((0, 30, 0)))   # the only seam the basin has is into the wheels' own walls, so a leak there stays in the block
half = half.cut(cq.Workplane('YZ').polyline([(-1, CUP_Z1-EDGE-1), (EDGE+1, CUP_Z1+1), (-1, CUP_Z1+1)]).close().extrude(200).translate((-100, 0, 0)))
for z in Z_CLAMP: half = half.cut(ycyl(1.7, BOLT_X, z, -1, 20)).cut(ycyl(1.7, -BOLT_X, z, -1, 20)).cut(ynut(BOLT_X, z, EAR_T-3.0, 20))   # clamps: M3 x 20, nut in the outer face
half = half.cut(ycyl(1.7, 0, Z_MID, -1, 40)).cut(ynut(0, Z_MID, EAR_T-3.0, 40))   # middle clamp: the same screw at the bottom of a hex pocket. Head and nut both fit it
half = half.cut(ycyl(1.7, BOLT_X, Z_JACK, -1, 20)).cut(ynut(BOLT_X, Z_JACK, -1, 2.8))   # jack: nut in the split face, the screw's tip pushes on the other half's plain ear
for sx in (1, -1): half = half.cut(ycyl(PIN_R, sx*BOLT_X, Z_PIN, -1, PIN_D))
for sx in (1, -1): half = half.cut(cq.Workplane('XY').box(20, 2*PRY_T, 20).translate((sx*(PRY_X+10), 0, PRY_Z-10)))
half2 = half.rotate((0, 0, 0), (0, 0, 1), 180)
if __name__ == '__main__':
    import os; HERE = os.path.dirname(os.path.abspath(__file__))
    OUT = os.path.join(HERE, '..', '..', 'parts', 'wheel')
    vh, vt = hub.val().Volume()/1000, tread.val().Volume()/1000
    print(f"hub {vh:.2f} cc -> {vh*1.05:.2f} g PA11 | tread {vt:.2f} cc -> {vt*1.03:.2f} g VytaFlex 40 | wheel {vh*1.05+vt*1.03:.2f} g + 3x M2 screws")
    print('valid', *[p.val().isValid() and p.solids().size() == 1 for p in (hub, tread, half, cap, washer)])
    for n, v in (('hub', hub), ('tread', tread), ('bearing', bearing)):
        cq.exporters.export(v, os.path.join(OUT, n+'.step'))
    for n, v in (('mould_half', half), ('mould_cap', cap), ('mould_washer', washer)):
        cq.exporters.export(v, os.path.join(OUT, 'mould', n+'.step'))
