/*
 * Command line for the 3D simulator.
 *
 *   run3d hit [rpm] [weapon 0..1] [fights]   a vertical spinner drives in at 2 m/s
 *   run3d drive [stick] [inverted] [aware] [tread] [drift_phase]
 *                                            travel speed and direction, with the
 *                                            tread that many times as stiff;
 *                                            aware 0 steers as if never flipped
 *   run3d wayup [rpm] [inverted] [fights]    hits, checking that the firmware
 *                                            knows which way up it is
 *   run3d check [cw]                         quick checks; fails with status 1. cw: with
 *                                            motors that turn it clockwise, as on
 *                                            the real robot
 *
 * Run it from firmware/, or set ARENA_XML.
 */

#include "world3d.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FOE_SPEED 2.0

static world3d_t w;

/* The opponent drives in for the first 0.2 s, then stops. */
static void charge(void) { world3d_drive_foe(&w, w.d->time < 0.2 ? FOE_SPEED : 0.0, 0.0); }

static double height(void) { return w.d->qpos[w.melty_q + 2]; }

/* Put a spinner 0.3 m in front, a little off centre, closing at FOE_SPEED. */
static void set_up_hit(double rpm, double weapon, long seed, bool inverted) {
    srand48(seed);
    world3d_reset(&w);
    world3d_place_foe(&w, 0.30 + 0.02 * drand48(), 0.18 * drand48() - 0.09, 3.14159265,
                      weapon, FOE_SPEED);
    world3d_place(&w, 0.0, 0.0, rpm, 6.2831853 * drand48(), inverted);
    w.state.upside_down = inverted;
}

typedef struct {
    double thrown, tilt, min_rpm, back_at;   /* m, rad, rpm, s (0 = never) */
    bool inverted;
} hit_result_t;

static hit_result_t run_hit(double secs) {
    hit_result_t r = { .min_rpm = 1e9 };
    while (w.d->time < secs) {
        charge();
        world3d_tick(&w, 0.0f, 0.0f, 0.0f);
        double rpm = fabs(world3d_rpm(&w));
        r.thrown = fmax(r.thrown, height() - 0.021);
        r.tilt = fmax(r.tilt, acos(fmax(-1.0, fmin(1.0, world3d_up(&w)))));
        if (w.d->time < 0.05) continue;
        if (rpm < r.min_rpm) {
            r.min_rpm = rpm;
            r.back_at = 0.0;
        } else if (r.back_at == 0.0 && rpm > 2000.0) {
            r.back_at = w.d->time;
        }
    }
    r.inverted = world3d_up(&w) < -0.9;
    return r;
}

static void hits(double rpm, double weapon, int fights) {
    double thrown = 0, most = 0, tilt = 0, min_rpm = 0;
    int inverted = 0, high = 0;
    for (int s = 1; s <= fights; s++) {
        set_up_hit(rpm, weapon, s, false);
        hit_result_t r = run_hit(2.0);
        thrown += r.thrown / fights;
        most = fmax(most, r.thrown);
        tilt += r.tilt * 57.2958 / fights;
        min_rpm += r.min_rpm / fights;
        inverted += r.inverted;
        high += r.thrown > 0.08;
    }
    printf("%4.0f rpm, weapon %.2f: thrown %3.0f mm on average, %3.0f at most, over 80 mm %3d%%; "
           "tips %2.0f deg; slows to %4.0f rpm; ends upside down %3d%% (%d of %d)\n",
           rpm, weapon, thrown * 1e3, most * 1e3, 100 * high / fights, tilt, min_rpm,
           100 * inverted / fights, inverted, fights);
}

/* Hit it while it drives, and time how long the firmware is wrong about which
 * way up it is while it spins fast enough to steer. */
static void wayup(double rpm, bool inverted, int fights) {
    double longest = 0.0, wrong_s = 0.0, spinning_s = 0.0;
    int turned = 0, wrong_at_end = 0, slow_at_end = 0;
    for (int s = 1; s <= fights; s++) {
        set_up_hit(rpm, 1.0, s, inverted);
        double run = 0.0;
        bool wrong = false;
        while (w.d->time < 3.0) {
            charge();
            world3d_tick(&w, 0.0f, 1.0f, world3d_trim(&w));
            wrong = w.state.upside_down != (world3d_up(&w) < 0.0);
            if (fabs(world3d_rpm(&w)) < 600.0) {
                run = 0.0;
                continue;
            }
            spinning_s += TICK_S;
            wrong_s += wrong ? TICK_S : 0.0;
            run = wrong ? run + TICK_S : 0.0;
            longest = fmax(longest, run);
        }
        turned += (world3d_up(&w) < 0.0) != inverted;
        bool slow = fabs(world3d_rpm(&w)) < 600.0;
        wrong_at_end += wrong && !slow;
        slow_at_end += slow;
    }
    printf("%4.0f rpm, starting %s: turned over %d of %d; wrong at the end %d, too slow to steer %d; "
           "wrong for %.2f%% of the time above 600 rpm, %.0f ms at the longest\n", rpm,
           inverted ? "upside down" : "upright", turned, fights, wrong_at_end, slow_at_end,
           100.0 * wrong_s / fmax(spinning_s, TICK_S), longest * 1e3);
}

typedef struct { double speed, dir, rpm, tilt; } travel_t;

/* Spin up, trim, then hold the stick up the arena. No walls, no opponent. */
static travel_t travel(double stick, bool inverted, bool aware) {
    world3d_reset(&w);
    world3d_open_floor(&w);
    w.never_flips = !aware;
    world3d_place(&w, 0.0, 0.0, 3500.0, 0.0, inverted);
    const mjtNum *q = w.d->qpos + w.melty_q;
    double x0 = 0, y0 = 0, rpm = 0, tilt = 0;
    int n = 0;
    for (int i = 0; i < 10000; i++) {
        bool go = i >= 4000;
        if (i == 6000) { x0 = q[0]; y0 = q[1]; }
        world3d_tick(&w, 0.0f, go ? (float)stick : 0.0f, world3d_trim(&w));
        if (i < 6000) continue;
        rpm += world3d_rpm(&w);
        tilt += acos(fmin(1.0, fabs(world3d_up(&w))));
        n++;
    }
    return (travel_t){ hypot(q[0] - x0, q[1] - y0) / (n * TICK_S),
                       atan2(q[1] - y0, q[0] - x0) * 57.2958, rpm / n, tilt / n * 57.2958 };
}

static int failed;

static void expect(const char *what, bool ok, double value) {
    printf("[%s] %s (%.3g)\n", ok ? " ok " : "FAIL", what, value);
    failed += !ok;
}

/* With every motor off, nothing may add energy: compare the moments when no
 * robot part is pressed against anything but tyres against the floor. */
static double energy_gained(long seed) {
    set_up_hit(3500.0, 1.0, seed, false);
    w.power = false;
    double last = 1e9, gain = 0.0;
    while (w.d->time < 1.0) {
        world3d_tick(&w, 0.0f, 0.0f, 0.0f);
        if (world3d_pressed(&w)) continue;
        double e = w.d->energy[0] + w.d->energy[1];
        gain = fmax(gain, e - last);
        last = e;
    }
    return gain;
}

/* Turn it over at speed. Returns how long the firmware takes to notice, s. */
static double notices_after(void) {
    bool before = w.state.upside_down;
    world3d_turn_over(&w);
    double t0 = w.d->time;
    while (w.state.upside_down == before && w.d->time < t0 + 1.0)
        world3d_tick(&w, 0.0f, 0.0f, world3d_trim(&w));
    return w.d->time - t0;
}

/* The most energy gained in one tick while flying free, spinning and tilted,
 * with the motors off, J. */
static double flight_gain(void) {
    world3d_reset(&w);
    world3d_open_floor(&w);
    world3d_place(&w, 0.0, 0.0, 3500.0, 0.0, false);
    w.d->qpos[w.melty_q + 2] = 0.3;
    w.d->qvel[w.melty_v + 2] = 1.0;
    w.d->qvel[w.melty_v + 3] = 40.0;
    w.power = false;
    double before = 0.0, first = 0.0;
    for (int i = 0; i < 400; i++) {
        mj_energyPos(w.m, w.d);
        mj_energyVel(w.m, w.d);
        before = w.d->energy[0] + w.d->energy[1];
        if (i == 0) first = before;
        world3d_tick(&w, 0.0f, 0.0f, 0.0f);
    }
    return before - first;
}

/* A sudden change of speed straight up, as from a kick. A board on springs swings
 * back through its mounts at nearly that speed. Returns its fastest swing, m/s. */
static double kicked(double by) {
    world3d_reset(&w);
    world3d_open_floor(&w);
    world3d_place(&w, 0.0, 0.0, 0.0, 0.0, false);
    w.d->qpos[w.melty_q + 2] = 0.3;
    w.power = false;
    world3d_tick(&w, 0.0f, 0.0f, 0.0f);
    w.d->qvel[w.melty_v + 2] += by;
    for (int i = 0; i < 40; i++) world3d_tick(&w, 0.0f, 0.0f, 0.0f);
    return w.board[BOARD_MAIN].worst;
}

/* The Viper's bar let into the top of our nylon, deeper each time, and left to cut
 * at a coarse step. Returns the largest gap between the cutting that was counted and
 * the energy the robots lost, J. Negative if it cannot load. */
static double cut_error(void) {
    double worst = 0.0, cut = 0.0;
    world3d_free(&w);
    if (!world3d_init(&w, "sim3d/foes/viper_bar.xml", 1.0)) return -1.0;
    w.weapon_full = 1152.0;
    w.m->opt.timestep = 1e-4;
    w.m->opt.disableflags |= mjDSBL_CONTACT;   /* only the cutting may take energy */
    world3d_raise_weapon(&w, -0.004);
    for (int n = 1; n <= 8; n++) {
        world3d_reset(&w);
        world3d_open_floor(&w);
        w.power = false;
        world3d_place(&w, 0.0, 0.0, 0.0, 0.0, false);
        world3d_place_foe(&w, 0.1665 - 0.005 * n, 0.0, 3.14159265, 1.0, 0.0);
        w.d->qpos[w.weapon_q] = 1.2;
        w.d->qpos[w.melty_q + 2] += 0.5;       /* clear of the floor and its springy tyres */
        w.d->qpos[w.foe_q + 2] += 0.5;
        double e[2];
        for (int i = 0; i <= 40; i++) {
            if (i == 0 || i == 40) {
                mj_fwdPosition(w.m, w.d);
                mj_energyPos(w.m, w.d);
                mj_energyVel(w.m, w.d);
                e[i / 40] = w.d->energy[0] + w.d->energy[1];
            }
            if (i < 40) world3d_tick(&w, 0.0f, 0.0f, 0.0f);
        }
        double counted = w.cut[0] + w.cut[1];
        worst = fmax(worst, fabs(counted - (e[0] - e[1])));
        cut += counted;
    }
    expect("the bar cuts our nylon, J", cut > 5.0, cut);
    return worst;
}

/* Share of two seconds at full stick, from speed, spent off the floor. */
static double hopping(bool inverted) {
    world3d_reset(&w);
    world3d_open_floor(&w);
    world3d_place(&w, 0.0, 0.0, 3000.0, 0.0, inverted);
    w.state.upside_down = inverted;
    int off = 0, n = 4000;
    for (int i = 0; i < n; i++) {
        world3d_tick(&w, 0.0f, 1.0f, world3d_trim(&w));
        off += w.d->qpos[w.melty_q + 2] > 0.0235;
    }
    return (double)off / n;
}

/* The most that car mode goes off the stick, in degrees, over four directions. */
static double car_astray(bool inverted) {
    double worst = 0.0;
    for (int k = 0; k < 4; k++) {
        double way = 0.2 + k * M_PI / 2.0, from[2];
        world3d_reset(&w);
        world3d_open_floor(&w);
        world3d_place(&w, 0.0, 0.0, 1500.0, 0.0, inverted);
        w.state.upside_down = inverted;
        w.cfg.tricks = true;
        for (int i = 0; i < 1000; i++) world3d_tick(&w, 0.0f, 0.0f, world3d_trim(&w));
        w.trick = TRICK_CAR;
        for (int i = 0; i < 12000 && w.tricks.phase != CAR_STOP; i++) world3d_tick(&w, 0.0f, 0.0f, 0.0f);
        for (int i = 0; i < 1500; i++) world3d_tick(&w, 0.0f, 0.0f, world3d_trim(&w));
        for (int i = 0; i < 1100; i++) {
            if (i == 700) for (int j = 0; j < 2; j++) from[j] = w.d->qpos[w.melty_q + j];
            world3d_tick(&w, (float)cos(way), (float)sin(way), world3d_trim(&w));
        }
        double went = atan2(w.d->qpos[w.melty_q + 1] - from[1], w.d->qpos[w.melty_q] - from[0]);
        worst = fmax(worst, fabs(remainder(went - way, 2.0 * M_PI)) * 180.0 / M_PI);
    }
    w.cfg.tricks = false;
    return worst;
}

static int check(void) {
    world3d_reset(&w);
    world3d_open_floor(&w);
    w.tyre_mu = 0.8;
    world3d_place(&w, 0.0, 0.0, 0.0, 0.0, false);
    while (world3d_rpm(&w) < 3000.0 && w.d->time < 5.0)
        world3d_tick(&w, 0.0f, 0.0f, world3d_trim(&w));
    expect("0 to 3000 rpm in 1.9 to 2.7 s, as the flat simulator", w.d->time > 1.9 && w.d->time < 2.7,
           w.d->time);
    double off = world3d_rpm(&w) / 9.549297 - (double)(w.cfg.spin_dir * w.est.omega);
    expect("the heading filter knows the spin within 1 rad/s", fabs(off) < 1.0, off);
    w.tyre_mu = 1.0;

    /* Any step has to keep the robot's clock and the world's together. */
    double step = w.m->opt.timestep;
    w.m->opt.timestep = 4e-5;
    world3d_reset(&w);
    for (int i = 0; i < 1000; i++) world3d_tick(&w, 0.0f, 0.0f, 0.0f);
    double drift = w.d->time / (1000 * TICK_S) - 1.0;
    expect("the world keeps the robot's time, share off", fabs(drift) < 1e-6, drift);
    /* Steering tips it onto its rim, which throws it into the air, unless the
     * wheels also oppose the rocking. */
    w.cfg.steer_slip_max = 0.2f;
    w.cfg.steer_flat_rpm = 2000.0f;
    double hop = hopping(false);
    expect("steering makes it hop, share off the floor", hop > 0.05, hop);
    w.cfg.rock_damp = 0.01f;
    hop = hopping(false);
    expect("not with the wheels opposing the rocking", hop < 0.01, hop);
    hop = hopping(true);
    expect("nor on its back", hop < 0.01, hop);
    w.cfg.steer_slip_max = w.cfg.steer_flat_rpm = w.cfg.rock_damp = 0.0f;
    double flown = flight_gain();
    expect("flying free adds no energy, J", flown < 0.05, flown);
    w.m->opt.timestep = step;

    double gain = 0.0;
    for (long s = 1; s <= 4; s++) gain = fmax(gain, energy_gained(s));
    expect("hits add no energy with the motors off, J", gain < 0.1, gain);

    travel_t up = travel(1.0, false, true), down = travel(1.0, true, true);
    expect("travels upright, m/s", up.speed > 0.1, up.speed);
    expect("spins the same way seen from above when upside down, rpm", down.rpm > 2500.0,
           down.rpm);
    double apart = remainder(up.dir - down.dir, 360.0);
    expect("goes the same way upside down as upright, within 15 deg", fabs(apart) < 15.0, apart);

    double astray = fmax(car_astray(false), car_astray(true));
    expect("car mode goes where the stick points, either way up, within 25 deg", astray < 25.0, astray);

    world3d_reset(&w);
    world3d_open_floor(&w);
    world3d_place(&w, 0.0, 0.0, 3500.0, 0.0, false);
    for (int i = 0; i < 400; i++) world3d_tick(&w, 0.0f, 0.0f, world3d_trim(&w));
    double over = notices_after();
    for (int i = 0; i < 1000; i++) world3d_tick(&w, 0.0f, 0.0f, world3d_trim(&w));
    double back = notices_after();
    expect("notices being turned over at speed within 0.1 s", over < 0.1, over);
    expect("and being turned back", back < 0.1 && !w.state.upside_down, back);
    double swung = kicked(4.0);
    expect("a 4 m/s kick swings the board at 3.4 to 4 m/s", swung > 3.4 && swung < 4.0, swung);
    double cut = cut_error();
    expect("cuts count for what the robots lose, J off", cut >= 0.0 && cut < 0.1, cut);
    return failed ? 1 : 0;
}

int main(int argc, char **argv) {
    const char *xml = getenv("ARENA_XML"), *cmd = argc > 1 ? argv[1] : "";
    if (!world3d_init(&w, xml ? xml : "sim3d/foes/vertical.xml", 1.0)) return 1;
    int status = 0;
    if (strcmp(cmd, "hit") == 0) {
        int fights = argc > 4 ? atoi(argv[4]) : 24;
        hits(argc > 2 ? atof(argv[2]) : 3500.0, argc > 3 ? atof(argv[3]) : 1.0,
             fights > 0 ? fights : 1);
    } else if (strcmp(cmd, "wayup") == 0) {
        int fights = argc > 4 ? atoi(argv[4]) : 24;
        wayup(argc > 2 ? atof(argv[2]) : 3500.0, argc > 3 && atoi(argv[3]),
              fights > 0 ? fights : 1);
    } else if (strcmp(cmd, "drive") == 0) {
        if (argc > 5 && atof(argv[5]) > 0.0) {
            w.tread_k *= atof(argv[5]);
            w.tread_c *= sqrt(atof(argv[5]));
        }
        if (argc > 6) w.cfg.drift_phase = (float)atof(argv[6]);
        travel_t t = travel(argc > 2 ? atof(argv[2]) : 1.0, argc > 3 && atoi(argv[3]),
                            argc <= 4 || atoi(argv[4]));
        printf("%.2f m/s towards %+.0f deg (90 is where the stick points), %.0f rpm, tilt %.1f deg, "
               "LED %+.0f deg off\n", t.speed, t.dir, t.rpm, t.tilt, (double)w.led_error * 57.2958);
    } else if (strcmp(cmd, "check") == 0) {
        if (argc > 2 && strcmp(argv[2], "cw") == 0) w.cfg.spin_dir = SPIN_CW;
        status = check();
    } else {
        fprintf(stderr, "usage: run3d hit|drive|wayup|check ...\n");
        status = 2;
    }
    world3d_free(&w);
    return status;
}
