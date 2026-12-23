#include <math.h>

#include "library.h"

float pi(int k) {
    float sum = 0.0f;
    float sign = 1.0f;
    for (int i = 0; i < k; i++) {
        sum += sign / (2.0f * i + 1.0f);
        sign = -sign;
    }
    return sum * 4.0f;
}

float e(int x) {
    float num = 1.0f + (1.0f/x);
    float e = powf(num, (float)x);
    return e;
}
