#include "sort.hpp"
#include "integral.hpp"

int *sort(int *array, size_t n) {
    while (n > 1) {
        bool swapped = false;
        for (size_t i = 1; i < n; ++i) {
            if (array[i - 1] > array[i]) {
                const int previous = array[i - 1];
                array[i - 1] = array[i];
                array[i] = previous;
                swapped = true;
            }
        }
        if (!swapped) {
            break;
        }
        --n;
    }
    return array;
}

float sin_integral(float a, float b, float e) {
    return integrate_sine(a, b, e, false);
}
