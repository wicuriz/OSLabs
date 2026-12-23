#include <math.h>

#include "library.h"

static int factorial(int n) {
    int res = 1;
    for (int i = 2; i <= n; i++) {
        res *= i;
    }
    return res;
}

float pi(int k) {
    float res = 1.0f;
    for (int i = 1; i <= k; i++) {
        float num = 4.0f*i*i;
        res *= num / (num - 1.0f);
    }
    return res * 2.0f;
}

float e(int x) {
    float sum = 0;
    for (int i = 0; i < x; i++) {
        sum += 1.0f / factorial(i);
    }
    return sum;
}
