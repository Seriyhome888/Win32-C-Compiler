#ifndef _MATH_H
#define _MATH_H

#define HUGE_VAL (+1e308 * 1e308)

double acos(double x);
double asin(double x);
double atan(double x);
double atan2(double y, double x);
double cos(double x);
double sin(double x);
double tan(double x);
double cosh(double x);
double sinh(double x);
double tanh(double x);
double exp(double x);
double frexp(double value, int* exp_out);
double ldexp(double x, int exp_val);
double log(double x);
double log10(double x);
double modf(double value, double* iptr);
double pow(double base, double exp_val);
double sqrt(double x);
double ceil(double x);
double fabs(double x);
double floor(double x);
double fmod(double x, double y);

#endif
