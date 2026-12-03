#include "sort.hpp"
#include "integral.hpp"

namespace {

size_t partition(int *array, size_t first, size_t last) {
    const int pivot = array[first + (last - first - 1) / 2];
    size_t left = first;
    size_t right = last - 1;

    for (;;) {
        while (array[left] < pivot) {
            ++left;
        }
        while (array[right] > pivot) {
            --right;
        }
        if (left >= right) {
            return right + 1;
        }
        const int previous = array[left];
        array[left] = array[right];
        array[right] = previous;
        ++left;
        --right;
    }
}

void quick_sort(int *array, size_t first, size_t last) {
    while (last - first > 1) {
        const size_t middle = partition(array, first, last);
        if (middle - first < last - middle) {
            quick_sort(array, first, middle);
            first = middle;
        } else {
            quick_sort(array, middle, last);
            last = middle;
        }
    }
}

}

int *sort(int *array, size_t n) {
    quick_sort(array, 0, n);
    return array;
}

float sin_integral(float a, float b, float e) {
    return integrate_sine(a, b, e, true);
}
