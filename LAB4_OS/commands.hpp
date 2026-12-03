#ifndef LAB4_COMMANDS_HPP
#define LAB4_COMMANDS_HPP

#include "sort.hpp"

#include <string>

struct Implementation {
    SortFunction *sort_array;
    IntegralFunction *integrate;
};

using SwitchImplementation = Implementation(void *context);

bool write_all(int fd, const std::string &text);
int run_commands(Implementation implementation, SwitchImplementation *switch_library = nullptr,
                 void *context = nullptr);

#endif
