#include "commands.hpp"

#include <dlfcn.h>
#include <unistd.h>

namespace {

struct Library {
    void *handle;
    Implementation implementation;
};

struct Runtime {
    Library library;
    int active;
};

const char *const paths[] = {"./libbubble.so", "./libhoare.so"};

void *load_symbol(void *handle, const char *name) {
    dlerror();
    void *symbol = dlsym(handle, name);
    const char *error = dlerror();
    if (error || !symbol) {
        const std::string message = error ? error : std::string("Символ недоступен: ") + name;
        write_all(STDERR_FILENO, message + '\n');
        return nullptr;
    }
    return symbol;
}

Library load_library(const char *path) {
    void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        write_all(STDERR_FILENO, std::string(dlerror()) + '\n');
        return {};
    }

    const Implementation implementation{
        reinterpret_cast<SortFunction *>(load_symbol(handle, "sort")),
        reinterpret_cast<IntegralFunction *>(load_symbol(handle, "sin_integral")),
    };
    if (!implementation.sort_array || !implementation.integrate) {
        dlclose(handle);
        return {};
    }
    return {handle, implementation};
}

Implementation switch_library(void *context) {
    auto &runtime = *static_cast<Runtime *>(context);
    const int next = 1 - runtime.active;
    const Library replacement = load_library(paths[next]);
    if (!replacement.handle) {
        return {};
    }

    dlclose(runtime.library.handle);
    runtime = {replacement, next};
    return runtime.library.implementation;
}

}

int main() {
    Runtime runtime{load_library(paths[0]), 0};
    if (!runtime.library.handle) {
        return 1;
    }

    const int status = run_commands(runtime.library.implementation, switch_library, &runtime);
    dlclose(runtime.library.handle);
    return status;
}
