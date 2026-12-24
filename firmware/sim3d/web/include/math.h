#pragma once
/* Just enough of <math.h> to build the simulator for WebAssembly without a C
 * library. The browser's Math supplies these; see build.sh and live.js. */
#define M_PI 3.14159265358979323846
float sinf(float); float cosf(float); float atanf(float); float atan2f(float, float);
float fmodf(float, float); float logf(float); double fmod(double, double);
#define sqrtf __builtin_sqrtf
#define fabsf __builtin_fabsf
#define copysignf __builtin_copysignf
#define fabs __builtin_fabs
#define floorf __builtin_floorf
#define isfinite(x) __builtin_isfinite(x)
#define isnan(x) __builtin_isnan(x)
static inline float hypotf(float a, float b) { return __builtin_sqrtf(a * a + b * b); }
double sin(double); double cos(double); double atan2(double, double);
double acos(double); double asin(double); double pow(double, double);
#define sqrt __builtin_sqrt
#define ceil __builtin_ceil
#define floor __builtin_floor
static inline double fmax(double a, double b) { return a > b ? a : b; }
static inline double fmin(double a, double b) { return a < b ? a : b; }
static inline double hypot(double a, double b) { return __builtin_sqrt(a * a + b * b); }
