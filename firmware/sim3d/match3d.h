#pragma once

/*
 * A whole match in three dimensions: world3d's bodies, the same simulated
 * driver as the flat simulator (or the all-in-one driver) and the same
 * opponents' drivers.
 */

#include "opponent.h"
#include "pilot.h"
#include "world3d.h"

#define MATCH3D_S 120.0
#define BIG_HIT3D_J 1.0       /* smaller hits do no damage */
#define HIT3D_GAP_S 0.15      /* contacts closer together are one hit */
#define BLOW_GAP_S 0.0015     /* and closer than this, one blow of it: a fast bar is back in 2.7 ms */
#define COUNT_OUT_S 10.0
#define PIN3D_S 5.0           /* the referee has the opponent let go after this */
#define UNSTICK_S 8.0         /* and lifts them apart if they are still stuck after this */

typedef enum {
    END_NONE = 0,
    END_WE_BROKE,             /* took all the damage a robot can */
    END_THEY_BROKE,
    END_WE_STOPPED,           /* counted out */
    END_THEY_STOPPED,
    END_WE_LED,               /* time ran out and the judges chose us */
    END_THEY_LED,
    END_WE_TAPPED,            /* gave up during the count: only with play_out */
    END_THEY_TAPPED,
    END_VOID                  /* the physics blew up: try a smaller step */
} end_t;

/* Real robots to fight instead of a made-up one. */
typedef enum { ROBOT_NONE = 0, ROBOT_VIPER_WEDGE, ROBOT_VIPER_BAR, ROBOT_VIPER_DRUM,
               ROBOT_DDT, ROBOT_FORKED_VERT, ROBOT_VIPER_LIFTER, ROBOT_HELIX,
               ROBOT_DOJO,        /* no robot: things to practise on */
               ROBOT_COUNT } robot_t;

typedef struct {
    opponent_kind_t opponent;
    robot_t robot;            /* if set, used instead of `opponent` */
    double blade_z;           /* m, a real robot's weapon this much higher */
    int   tactic;             /* index into tactics[] */
    double strength;          /* of every part, times the default; 0 = nothing breaks */
    double foe_ease;          /* below 1, a weaker opponent to practise on: its parts, push and weapon speed */
    double tyre_mu;
    double floor;           /* grip of the floor for both robots' tyres, times normal */
    double head_start_s;      /* the opponent waits while we spin up in place */
    double contact_s, contact_damping;   /* hard contacts: see world3d_contacts() */
    double stun_s_per_j;      /* the opponent stops driving this long after a hit */
    build3d_t build;          /* what the melty is made like */
    double throttle;          /* attack_throttle_max */
    double battery_a;         /* each motor's current limit */
    double steer_slip_max;    /* no steering past this wheelspin; 0 = always steer */
    double steer_flat_rpm;    /* full steering only from this spin up; 0 = always */
    double wobble_max;        /* calm wobbles bigger than this, rad; 0 = never */
    double rock_damp;         /* settle rocking with the wheels, throttle per rad/s; 0 = never */
    double spin_dir;          /* +1 counter-clockwise, -1 clockwise */
    double step_s;            /* physics step near contact */
    double speed_cal_error;
    brain_tuning_t tune;      /* the all-in-one driver's */
    double hold_below, hold_until;   /* see app_config_t */
    bool  shake;              /* shake loose when held still: see app_config_t */
    bool  ignore_tilt;        /* the firmware's heading as it was, without estimation/attitude.h */
    bool  learn_creep;        /* the firmware learns the heading's creep from the trimming */
    bool  beginner;           /* a clumsy person drives, whatever the tactic */
    bool  play_out;           /* a broken robot stops and is counted out, or its
                                 driver taps out, instead of losing at once */
    bool  camera;             /* drive through the simulated camera */
    bool  practice;           /* the opponent stands still, nothing breaks and nobody counts */
    unsigned seed;
} match3d_config_t;
void match3d_config_default(match3d_config_t *c);

/* One judge's points, SPARC style: 5 for aggression, 6 each for control and
 * damage, shared between the robots. These are ours; the rest are theirs. */
#define JUDGES 3
#define JUDGE_POINTS 17
typedef struct { int aggression, control, damage; } card_t;

/* What can break: our two motors, their left and right wheel and their weapon,
 * then each robot's frame and its electronics, either of which stops it. */
enum { PART_MOTOR_A, PART_MOTOR_B, PART_FOE_L, PART_FOE_R, PART_WEAPON,
       PART_FRAME, PART_FOE_FRAME, PART_BOARD, PART_FOE_BOARD, PART_COUNT };

typedef struct {
    world3d_t w;
    match3d_config_t cfg;
    pilot_t pilot;
    opponent_t opp;           /* only its driver; world3d moves the body */
    unsigned long tick;
    end_t end;

    double hurt_melty, hurt_foe;        /* J, from hits of BIG_HIT3D_J or more */
    double hit_melty, hit_foe, since_contact;
    double wear[PART_COUNT];            /* 1 = broken */
    double blow[PART_COUNT];            /* the blow being struck, J */
    double since_blow, board_arena;     /* our electronics' wear from walls, floor and roof */
    double biggest_melty, biggest_foe;
    int    hits_melty, hits_foe;
    double foe_down_s;                  /* lying on its back */
    double foe_tilt_s;                  /* propped up on an edge */
    bool   foe_settling;                /* weapon off until it lies flat */
    double melty_slow_s, melty_mark_x, melty_mark_y, melty_mark_t, melty_wants_s;
    double foe_mark_x, foe_mark_y, foe_mark_t, foe_wants_s;
    float  stick_x, stick_y;            /* what guac is being told to do */
    double stunned_until;
    double pinned_s;
    double let_go_until;      /* s: the opponent is backing off */
    int    parted;            /* times they were lifted apart */
    int    pins, flips_melty, flips_foe;
    bool   over_melty, over_foe;
    double air_max;
    double rpm_sum, path;
    int    dead;                        /* 1 we are, 2 they are: broken, not yet out */
    double dead_at, tap_after;
    double chase_us, chase_them;        /* s spent going for the other one */
    bool   slowed_us, slowed_them;      /* a hit has slowed its weapon, and it is not back yet */
    double hold_us, hold_them;          /* s the other one was helpless */
    card_t cards[JUDGES];               /* when time runs out */
    double last_x, last_y;
} match3d_t;

/* xml_dir holds the opponents' files. Returns false if one does not load. */
bool match3d_init(match3d_t *m, const match3d_config_t *c, const char *xml_dir);
void match3d_free(match3d_t *m);
/* One firmware tick, driven by the simulated driver, or with the sticks in
 * `hand` if that is not NULL. Once the match has ended, both are switched off
 * and coast. */
void match3d_step(match3d_t *m, const pilot_out_t *hand);
/* Seconds the referee has been counting; negative when it is us. 0 = no count. */
double match3d_count(const match3d_t *m);
double match3d_time(const match3d_t *m);
bool match3d_won(end_t e);
const char *match3d_end_name(end_t e);
/* Name used for files and on the command line, or NULL. */
const char *match3d_foe_name(opponent_kind_t k);
const char *match3d_robot_name(robot_t r);     /* NULL for ROBOT_NONE */
