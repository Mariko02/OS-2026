#ifndef LAB4_SORT_HPP
#define LAB4_SORT_HPP

#include <stddef.h>

extern "C" int *sort(int *array, size_t n);
extern "C" float sin_integral(float a, float b, float e);

using SortFunction = decltype(sort);
using IntegralFunction = decltype(sin_integral);

#endif
