#pragma once
/* The flat simulator's <math.h>, and what the 3D one needs in double. */
#include "../../../sim/web/include/math.h"
double sin(double); double cos(double); double atan2(double, double);
double acos(double); double asin(double); double pow(double, double);
#define sqrt __builtin_sqrt
#define ceil __builtin_ceil
#define floor __builtin_floor
static inline double fmax(double a, double b) { return a > b ? a : b; }
static inline double fmin(double a, double b) { return a < b ? a : b; }
static inline double hypot(double a, double b) { return __builtin_sqrt(a * a + b * b); }
