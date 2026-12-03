#include "commands.hpp"

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <vector>
#include <unistd.h>

bool write_all(int fd, const std::string &text) {
    size_t offset = 0;
    while (offset < text.size()) {
        const ssize_t written = write(fd, text.data() + offset, text.size() - offset);
        if (written < 0 && errno == EINTR) {
            continue;
        }
        if (written <= 0) {
            return false;
        }
        offset += static_cast<size_t>(written);
    }
    return true;
}

namespace {

bool is_space(char ch) {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\v' || ch == '\f';
}

void skip_spaces(const std::string &line, size_t &pos) {
    while (pos < line.size() && is_space(line[pos])) {
        ++pos;
    }
}

bool parse_int(const std::string &line, size_t &pos, int &value) {
    const bool negative = line[pos] == '-';
    if (negative || line[pos] == '+') {
        ++pos;
    }
    const size_t first_digit = pos;
    const unsigned limit = negative ? -(INT_MIN + 1) + 1U : INT_MAX;
    unsigned magnitude = 0;

    while (pos < line.size() && !is_space(line[pos])) {
        const char ch = line[pos++];
        if (ch < '0' || ch > '9') {
            return false;
        }
        const unsigned digit = static_cast<unsigned>(ch - '0');
        if (magnitude > (limit - digit) / 10) {
            return false;
        }
        magnitude = magnitude * 10 + digit;
    }
    if (pos == first_digit) {
        return false;
    }
    if (negative) {
        value = magnitude == limit ? INT_MIN : -static_cast<int>(magnitude);
    } else {
        value = static_cast<int>(magnitude);
    }
    return true;
}

void append_number(std::string &result, int value) {
    unsigned magnitude = static_cast<unsigned>(value);
    if (value < 0) {
        result += '-';
        magnitude = 0U - magnitude;
    }
    char digits[sizeof(unsigned) * CHAR_BIT];
    size_t count = 0;
    do {
        digits[count++] = static_cast<char>('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude != 0);
    while (count != 0) {
        result += digits[--count];
    }
}

bool run_integral(const std::string &line, size_t pos, IntegralFunction *integrate) {
    float args[3];
    for (float &arg : args) {
        const char *start = line.c_str() + pos;
        char *end;
        errno = 0;
        arg = strtof(start, &end);
        if (end == start || errno == ERANGE || !isfinite(arg) ||
            (*end != '\0' && !is_space(*end))) {
            return write_all(STDERR_FILENO, "Ожидалась команда 2 A B e.\n");
        }
        pos = static_cast<size_t>(end - line.c_str());
        skip_spaces(line, pos);
    }
    if (pos != line.size()) {
        return write_all(STDERR_FILENO, "Ожидалась команда 2 A B e.\n");
    }
    const float result = integrate(args[0], args[1], args[2]);
    if (!isfinite(result)) {
        return write_all(STDERR_FILENO, "Недопустимый шаг интегрирования.\n");
    }
    return write_all(STDOUT_FILENO, std::to_string(result) + '\n');
}

bool run_line(const std::string &line, Implementation &implementation,
              SwitchImplementation *switch_library, void *context) {
    size_t pos = 0;
    skip_spaces(line, pos);
    if (pos == line.size()) {
        return true;
    }

    const char command = line[pos++];
    if (pos < line.size() && !is_space(line[pos])) {
        return write_all(STDERR_FILENO, "Неизвестная команда.\n");
    }
    skip_spaces(line, pos);
    if (command == '0' && switch_library && pos == line.size()) {
        const Implementation next = switch_library(context);
        if (next.sort_array) {
            implementation = next;
        }
        return true;
    }
    if (command == '2') {
        return run_integral(line, pos, implementation.integrate);
    }
    if (command != '1') {
        return write_all(STDERR_FILENO, "Неизвестная команда.\n");
    }

    std::vector<int> array;
    while (pos < line.size()) {
        int value;
        if (!parse_int(line, pos, value)) {
            return write_all(STDERR_FILENO, "Ожидалось целое число типа int.\n");
        }
        array.push_back(value);
        skip_spaces(line, pos);
    }

    const int *sorted = implementation.sort_array(array.data(), array.size());
    std::string result;
    for (size_t i = 0; i < array.size(); ++i) {
        if (i != 0) {
            result += ' ';
        }
        append_number(result, sorted[i]);
    }
    result += '\n';
    return write_all(STDOUT_FILENO, result);
}

}

int run_commands(Implementation implementation, SwitchImplementation *switch_library, void *context) {
    char buffer[4096];
    std::string line;

    for (;;) {
        const ssize_t count = read(STDIN_FILENO, buffer, sizeof(buffer));
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            write_all(STDERR_FILENO, "Ошибка чтения.\n");
            return 1;
        }
        if (count == 0) {
            return run_line(line, implementation, switch_library, context) ? 0 : 1;
        }

        for (ssize_t i = 0; i < count; ++i) {
            if (buffer[i] != '\n') {
                line += buffer[i];
                continue;
            }
            if (!run_line(line, implementation, switch_library, context)) {
                return 1;
            }
            line.clear();
        }
    }
}
