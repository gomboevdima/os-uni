#include "contract.h"
#include <math.h>

float sin_integral(float a, float b, float e) {
    if (!isfinite(a) || !isfinite(b) || !isfinite(e) || e <= 0 || a > b) {
        return NAN;
    }

    float sum = 0;
    while (a < b) {
        float curr_r = a + e;
        if (curr_r > b) curr_r = b;
        if (curr_r <= a) return NAN;
        sum += (curr_r - a) * (sinf(a) + sinf(curr_r)) / 2;
        a = curr_r;
    }

    return sum;
}

float area(float a, float b) {
    return (a * b) / 2;
}
