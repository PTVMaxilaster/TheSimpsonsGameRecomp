#ifndef _MATH_H
#define _MATH_H
#ifdef __cplusplus
extern "C" {
#endif
#include <features.h>
#define __NEED_float_t
#define __NEED_double_t
#include <bits/alltypes.h>
#define NAN __builtin_nanf("")
#define INFINITY __builtin_inff()
#define HUGE_VALF INFINITY
#define HUGE_VAL ((double)INFINITY)
#define HUGE_VALL ((long double)INFINITY)
#define MATH_ERRNO 1
#define MATH_ERREXCEPT 2
#define math_errhandling 2
#define FP_ILOGBNAN (-1-0x7fffffff)
#define FP_ILOGB0 FP_ILOGBNAN
#define FP_NAN 0
#define FP_INFINITE 1
#define FP_ZERO 2
#define FP_SUBNORMAL 3
#define FP_NORMAL 4
int __fpclassify(double);
int __fpclassifyf(float);
int __fpclassifyl(long double);
#define fpclassify(x) (sizeof(x)==sizeof(float)?__fpclassifyf(x):sizeof(x)==sizeof(double)?__fpclassify(x):__fpclassifyl(x))
#define isinf(x) (sizeof(x)==sizeof(float)?(__FLOAT_BITS(x)&0x7fffffff)==0x7f800000:sizeof(x)==sizeof(double)?(__DOUBLE_BITS(x)&-1ULL>>1)==0x7ffULL<<52:__fpclassifyl(x)==FP_INFINITE)
#define isnan(x) (sizeof(x)==sizeof(float)?(__FLOAT_BITS(x)&0x7fffffff)>0x7f800000:sizeof(x)==sizeof(double)?(__DOUBLE_BITS(x)&-1ULL>>1)>0x7ffULL<<52:__fpclassifyl(x)==FP_NAN)
#define isfinite(x) (sizeof(x)==sizeof(float)?(__FLOAT_BITS(x)&0x7fffffff)<0x7f800000:sizeof(x)==sizeof(double)?(__DOUBLE_BITS(x)&-1ULL>>1)<0x7ffULL<<52:__fpclassifyl(x)>FP_INFINITE)
#define isless(x,y) __tg_pred_2(x,y,__isless)
#define islessequal(x,y) __tg_pred_2(x,y,__islessequal)
#define islessgreater(x,y) __tg_pred_2(x,y,__islessgreater)
#define isgreater(x,y) __tg_pred_2(x,y,__isgreater)
#define isgreaterequal(x,y) __tg_pred_2(x,y,__isgreaterequal)
#include_next <math.h>
#ifdef __cplusplus
}
#endif
#endif
