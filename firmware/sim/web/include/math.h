#pragma once
/* Just enough of <math.h> to build the simulator for WebAssembly without a C
 * library. The browser's Math supplies these; see build.sh and index.html. */
#define M_PI 3.14159265358979323846
float sinf(float); float cosf(float); float atanf(float); float atan2f(float, float);
float fmodf(float, float); float logf(float); double fmod(double, double);
#define sqrtf __builtin_sqrtf
#define fabsf __builtin_fabsf
#define fabs __builtin_fabs
#define floorf __builtin_floorf
#define isfinite(x) __builtin_isfinite(x)
#define isnan(x) __builtin_isnan(x)
static inline float hypotf(float a, float b) { return __builtin_sqrtf(a * a + b * b); }
