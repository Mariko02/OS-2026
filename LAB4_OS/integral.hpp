#ifndef LAB4_INTEGRAL_HPP
#define LAB4_INTEGRAL_HPP

#include <math.h>

inline float integrate_sine(float a, float b, float e, bool trapezoids) {
    if (!isfinite(a) || !isfinite(b) || !isfinite(e) || e <= 0) {
        return NAN;
    }
    if (a == b) {
        return 0;
    }

    const double start = a < b ? a : b;
    const double end = a < b ? b : a;
    const double step = e;
    if (start + step == start || end - step == end) {
        return NAN;
    }

    double sum = 0;
    double left_value = sin(start);
    for (double left = start; left < end;) {
        double right = left + step;
        if (right > end) {
            right = end;
        }
        const double width = right - left;
        if (trapezoids) {
            const double right_value = sin(right);
            sum += width * (left_value + right_value) / 2;
            left_value = right_value;
        } else {
            sum += width * left_value;
            left_value = sin(right);
        }
        left = right;
    }
    return static_cast<float>(a > b && sum != 0 ? -sum : sum);
}

#endif
