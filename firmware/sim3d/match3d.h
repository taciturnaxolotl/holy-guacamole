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
#define COUNT_OUT_S 10.0
#define PIN3D_S 5.0           /* a referee parts them after this */

typedef enum {
    END_NONE = 0,
    END_WE_BROKE,             /* took all the damage a robot can */
    END_THEY_BROKE,
    END_WE_STOPPED,           /* counted out */
    END_THEY_STOPPED,
    END_WE_LED,               /* time ran out with more damage done */
    END_THEY_LED,
    END_VOID                  /* the physics blew up: try a smaller step */
} end_t;

typedef struct {
    opponent_kind_t opponent;
    int   tactic;             /* index into tactics[] */
    double tough_j;           /* damage either robot takes before it breaks */
    double tyre_mu;
    double tread;             /* vertical tread stiffness, times the default */
    double head_start_s;      /* the opponent waits while we spin up in place */
    double contact_s, contact_damping;   /* hard contacts: see world3d_contacts() */
    double stun_s_per_j;      /* the opponent stops driving this long after a hit */
    double wheel_inertia;     /* times the default */
    double battery_a;         /* each motor's current limit */
    double steer_slip_max;    /* no steering past this wheelspin; 0 = always steer */
    double step_s;            /* physics step near contact */
    double speed_cal_error;
    brain_tuning_t tune;      /* the all-in-one driver's */
    double hold_below, hold_until;   /* see app_config_t */
    bool  beginner;           /* a clumsy person drives, whatever the tactic */
    bool  camera;             /* drive through the simulated camera */
    unsigned seed;
} match3d_config_t;
void match3d_config_default(match3d_config_t *c);

typedef struct {
    world3d_t w;
    match3d_config_t cfg;
    pilot_t pilot;
    opponent_t opp;           /* only its driver; world3d moves the body */
    unsigned long tick;
    end_t end;

    double hurt_melty, hurt_foe;        /* J, from hits of BIG_HIT3D_J or more */
    double hit_melty, hit_foe, since_contact;
    double biggest_melty, biggest_foe;
    int    hits_melty, hits_foe;
    double foe_down_s;                  /* lying on its back */
    double melty_slow_s, foe_mark_x, foe_mark_y, foe_mark_t, foe_wants_s;
    double stunned_until;
    double pinned_s;
    int    pins, flips_melty, flips_foe;
    bool   over_melty, over_foe;
    double air_max;
    double rpm_sum, path;
    double last_x, last_y;
} match3d_t;

/* xml_dir holds the opponents' files. Returns false if one does not load. */
bool match3d_init(match3d_t *m, const match3d_config_t *c, const char *xml_dir);
void match3d_free(match3d_t *m);
/* One firmware tick, driven by the simulated driver, or with the sticks in
 * `hand` if that is not NULL. */
void match3d_step(match3d_t *m, const pilot_out_t *hand);
double match3d_time(const match3d_t *m);
bool match3d_won(end_t e);
const char *match3d_end_name(end_t e);
/* Name used for files and on the command line, or NULL. */
const char *match3d_foe_name(opponent_kind_t k);
