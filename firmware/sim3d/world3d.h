#pragma once

/*
 * The robot in three dimensions, for what the flat simulator leaves out: being
 * thrown, tipped and turned over. MuJoCo does the bodies and contacts; the
 * heading filter and drive control are the firmware's own, fed by simulated
 * IMUs. arena.xml describes the melty and foes/ the opponents.
 */

#include "app/control_loop.h"
#include "app/tricks.h"
#include "estimation/attitude.h"
#include "estimation/ekf.h"

#include <mujoco/mujoco.h>
#include <stdbool.h>

#define TICK_S 0.0005
#define FATIGUE 6.4     /* electronics' life against the size of a shake: see world3d.c */

/* What the melty is made like, for asking what a better one would be. Times the
 * real robot's, except where it says. It always weighs 454 g. */
typedef struct {
    double wheel_inertia;  /* of a wheel with its rotor */
    double wheel_r;
    double wheel_out;      /* how far out the wheels sit */
    double kv;             /* same size of motor, wound differently */
    double motor_size;     /* torque per amp of heat: resistance divided by this */
    double rim;            /* spin inertia: weight moved out to the rim */
    double tilt;           /* inertia against tipping */
    double size;           /* of the frame, ring and wheel spacing */
    double tooth;          /* how far the teeth stick out */
    double tread;          /* vertical stiffness */
    double ring_z;         /* the ring raised from the middle of the frame, m */
    bool   feet;           /* low-friction feet front and back */
} build3d_t;
extern const build3d_t build3d_default;

/* A circuit board on its mounts, as a weight on springs: it swings when its robot
 * is struck, and the bending cracks its joints. Seen from its robot. */
#define MAX_GEOMS 64
#define MAX_PROPS 8
typedef struct {
    int    body, v;        /* the robot's body, and where its speed starts in qvel */
    mjtNum at[3];          /* where on that body, m */
    double rate[3];        /* how fast it swings along each axis, rad/s */
    double breaks[3];      /* one full swing this fast breaks it, m/s */
    bool   ready;
    mjtNum before[3];      /* its mounts' speed one step ago, m/s */
    double off[3], speed[3], far[3];   /* from its mounts, and the most this half swing */
    double worst;          /* fastest swing yet, m/s */
} board_t;
enum { BOARD_MAIN, BOARD_ESC, BOARD_FOE, BOARDS };

typedef struct {
    mjModel *m;
    mjData *d;
    app_config_t cfg;
    app_state_t state;
    float accel_z;         /* IMU A's, averaged over the last tick */
    tricks_t tricks;
    trick_t trick;         /* what the tricks switch asks for */
    float way[2];          /* which way each ESC turns its motor: +1 as usual, -1 reversed */
    int   told[2];         /* DShot commands heard in a row */
    ekf_t ekf;
    attitude_t attitude;
    heading_estimate_t est;
    bool power;            /* false = every motor off */
    bool motors;           /* false = only ours off */
    bool brake;            /* throttle down for now: see brain.h */
    const app_command_t *radio;   /* a real radio's switches: arm, mode, attack. NULL = armed, DRIFT, attack held */
    bool never_flips;      /* steer as if always upright, as the firmware once did */

    float duty[2], amps[2], ceil[2], volts;
    float led_error;       /* the heading LED's dot against straight ahead, rad */
    float shown_prev;

    float battery_limit_a, phase_limit_a;   /* each motor's */
    float motor_k, motor_r;                 /* V per rad/s, and N m per A; ohm */
    double wheel_r, wheel_out;

    double tyre_mu;
    double tread_k, tread_c;                /* N/m and N s/m, each tyre */
    int melty_body, foe_body;
    int melty_q, melty_v, foe_q, foe_v, weapon_q, weapon_v, wheel_v[2], foe_wheel_v[2], tyre_geom[2], floor_geom, frame_geom;
    int motor_u[2], foe_wheel_u[2], weapon_u, arm_u;   /* where each motor sits in ctrl */
    int gyro_s, acc_s[3];                              /* and each sensor in sensordata */
    bool has_weapon;
    double foe_wheel_r, foe_track;   /* m, read from its model */
    double foe_reach;      /* m, the farthest its weapon gets from its middle */
    int    arm_q;          /* its lifting arm's angle in qpos; -1 = no arm */
    double arm_target, arm_asked;    /* rad: where it should go, and is told now */
    double weapon_full;    /* rad/s at full speed */
    double weapon_torque;  /* N m */
    double weapon_target;  /* rad/s; below zero = turning the other way */
    double weapon_brake;   /* N m, when told to slow down */
    float accel_gain;      /* what the accelerometers read against the truth */

    /* Energy lost in contacts between the robots since the last read, J, by who
     * took it. */
    double hurt_melty, hurt_foe;
    /* The share of that which landed on a part that can break. Our shell is the
     * nylon, not the steel ring round it. */
    double hurt_motor[2], hurt_foe_wheel[2], hurt_weapon, hurt_shell;
    double cut[2];         /* and what went into slicing nylon off us and them */
    /* Where the hardest contact between the robots landed since the last read, seen
     * from us (0) and from them (1), m, and the energy that side took, J. Whoever
     * reads it sets hit_most back to 0. */
    double hit_at[2][3], hit_most[2];
    bool   motor_dead[2], foe_wheel_dead[2], weapon_dead;
    /* How well a damaged part still works, 0 to 1. */
    double motor_left[2], foe_wheel_left[2], weapon_left;
    int    tooth[2][2], teeth[2];       /* what slices: our two, and theirs */
    int    nylon[2][MAX_GEOMS], nylons[2];   /* and what each robot has to slice */
    double give[MAX_GEOMS];   /* how much of a hit each shape soaks up, relatively */

    board_t board[BOARDS];
    /* Life used up by each robot's electronics since the last read, 1 = all of it,
     * and the part of it that came from the arena and not the other robot. */
    double tired_melty, tired_foe, tired_melty_arena;
    double since_foe;         /* s since the robots touched */
    /* Loose things that are neither robot, in the dojo. */
    int    props, prop_q[MAX_PROPS], prop_v[MAX_PROPS], laid, waiting;
    /* Energy lost in all our contacts with those and the opponent, J, and where the
     * last one was, m. Never set back. */
    double knocked, knocked_at[3];
    /* And lost by the melty scraping its body or teeth on the arena. */
    double lost_wall, lost_floor;
} world3d_t;

/* Returns false, with a message on stderr, if the model does not load. */
bool world3d_init(world3d_t *w, const char *xml, double tyre_mu);
void world3d_foe_grip(world3d_t *w, double scale);     /* the opponent's tyres, times normal */
void world3d_free(world3d_t *w);

/* Everything back to its start and switched on. */
void world3d_reset(world3d_t *w);
/* Stand the loose things back up where they began, but for any that we are on. */
/* Asks for the things in `what` (LAY_*) at home and the rest out of the way. */
enum { LAY_PINS = 1, LAY_BALL = 2, LAY_BLOCK = 4, LAY_POSTS = 8, LAY_ALL = 15 };
void world3d_lay(world3d_t *w, int what);
/* Puts down what was asked for once the melty is not in its place. */
void world3d_lay_step(world3d_t *w);
/* No walls and no opponent, until the next reset. */
void world3d_open_floor(world3d_t *w);

/* Change the model after loading: how long hard contacts take (s) and how much
 * they damp (1 = no bounce). */
void world3d_contacts(world3d_t *w, double time_s, double damping);
/* Make the melty some other way. Call once, before the match. */
void world3d_build(world3d_t *w, const build3d_t *b);

/* Move the opponent's weapon up its body, m. */
void world3d_raise_weapon(world3d_t *w, double z);

/* Place the melty at (x, y) spinning at `rpm` the way its motors turn it, turned to `heading`, upside down
 * or not. */
void world3d_place(world3d_t *w, double x, double y, double rpm, double heading,
                   bool inverted);
/* Turn the melty over where it is, spinning the same way seen from above. */
void world3d_turn_over(world3d_t *w);
/* Place the opponent at (x, y) facing `heading`, with its weapon at `share` of
 * full speed, moving forwards at `speed`. */
void world3d_place_foe(world3d_t *w, double x, double y, double heading, double share,
                       double speed);

/* The opponent's forward speed, m/s, and turn rate, rad/s counter-clockwise,
 * until told otherwise. On its back it still goes the way it is told. */
/* Put an opponent's wheel (0 left, 1 right) on, or take it off. */
void world3d_foe_wheel(world3d_t *w, int k, bool on);
void world3d_drive_foe(world3d_t *w, double speed, double turn);

/* One firmware tick, with the sticks held as given. */
void world3d_tick(world3d_t *w, float stick_x, float stick_y, float trim);
/* The trim a driver gives to keep the LED ahead. */
float world3d_trim(const world3d_t *w);
/* Puts right at once what it believes about its heading and which way up it is, if it
 * lies flat and hardly turns. For a page whose driver has no trim stick to hand. */
void world3d_line_up(world3d_t *w);

double world3d_rpm(const world3d_t *w);       /* seen from above; + is the way its motors turn it */
double world3d_up(const world3d_t *w);        /* 1 upright, -1 on its back */
double world3d_foe_up(const world3d_t *w);
bool world3d_pressed(const world3d_t *w);     /* anything touching but tyres on the floor */
