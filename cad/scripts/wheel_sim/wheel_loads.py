#!/usr/bin/env python3
"""Closed-form checks: loads, MR128, floor scrub, heat, free-ring limit. Bell mass/radius are guesses (motor is 44 g total)."""
import numpy as np
RT, RC, HW = .021, .05745, .006; mw, mt, Iw = 11.0e-3, 5.1e-3, 2.86e-6; mb, xb, Ib = 25e-3, .038, 25e-3*.0125**2; N = .454*9.81/2; mu = .9
print('rpm | axial N | gyro N.m (wheel, +bell) | MR128 radial N | P0 N (rating 274) | scrub W | tread C rise per 2 min (all heat stays)')
for rpm in (2000, 3000, 4000, 5000):
    w = rpm*np.pi/30; ww = w*RC/RT; Fa = w*w*(mw*RC+mb*xb); Gw, Gt = Iw*w*ww, (Iw+Ib)*w*ww; Fr = Gt/.028
    P0 = max(Fr, .6*Fr+.5*Fa); x = np.linspace(-HW, HW, 201); vs = np.abs(w*x); scrub = mu*N*vs.mean()
    print(f'{rpm} | {Fa:.0f} | {Gw:.2f}, {Gt:.2f} | {Fr:.0f} | {P0:.0f} | {scrub:.2f} | {scrub*120/(mt*1800):.0f}   L10 h {(544/max(.56*Fr+1.0*Fa, Fr))**3*1e6/(rpm*RC/RT*60):.0f}')
print('slip at tread edges: +-%.1f%% at 12 mm wide, +-%.1f%% at 9 mm' % (100*6/57.45, 100*4.5/57.45))
for g, m in (('40A', .394), ('50A', .847), ('60A', 1.18)): print(g, 'free ring runs away above %.0f rpm' % (np.sqrt(m*1e6/1030)/.0195*RT/RC*30/np.pi))
print('cord tension per turn at 4000 rpm, 8 turns, carrying the whole tread: %.1f N' % (mt*(4000*np.pi/30*RC/RT)**2*.0195/(2*np.pi)/8))
