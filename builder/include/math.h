#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#define M_PI 3.14159265358979323846
#define M_PI_2 1.57079632679489661923
#define INFINITY __builtin_inff()
#define HUGE_VAL __builtin_huge_val()
#define NAN __builtin_nanf("")
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf(x)
#define isfinite(x) __builtin_isfinite(x)
#define signbit(x) __builtin_signbit(x)
double tanh(double), sinh(double), cosh(double), cbrt(double), log1p(double), expm1(double), sin(double), cos(double), tan(double), atan(double), atan2(double, double), asin(double), acos(double), pow(double, double), sqrt(double), fabs(double), floor(double), ceil(double), fmod(double, double), exp(double), log(double), log10(double), log2(double), ldexp(double, int), frexp(double, int*), modf(double, double*), round(double), rint(double), trunc(double), fmin(double, double), fmax(double, double), hypot(double, double), copysign(double, double), sinh(double), cosh(double), tanh(double), scalbn(double, int);
float tanhf(float), sinhf(float), coshf(float), cbrtf(float), log1pf(float), expm1f(float), remainderf(float, float), fdimf(float, float), sinf(float), cosf(float), tanf(float), atanf(float), atan2f(float, float), asinf(float), acosf(float), powf(float, float), sqrtf(float), fabsf(float), floorf(float), ceilf(float), fmodf(float, float), expf(float), logf(float), log10f(float), log2f(float), exp2f(float), roundf(float), rintf(float), truncf(float), fminf(float, float), fmaxf(float, float), hypotf(float, float), copysignf(float, float), modff(float, float*);
long lround(double), lroundf(float), lrint(double), lrintf(float); 
#ifdef __cplusplus
}
#endif
