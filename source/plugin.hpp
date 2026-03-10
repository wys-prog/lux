#pragma once

#include <vector>
#include <lua.hpp>
#include <iostream>
#include <filesystem>

#include "colors.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace fs = std::filesystem;

using setup_fn = int32_t(*)(lua_State*);

inline void load_plugins(lua_State* L, const fs::path& libdir) {
  std::cout << GRAY << "[server]: loading plugins ... " << RESET << std::endl;
  if (!fs::exists(libdir)) return;

  for (const auto& entry : fs::directory_iterator(libdir)) {

    if (!entry.is_regular_file())
      continue;

#ifdef _WIN32
    if (entry.path().extension() != ".dll")
      continue;
#else
#ifdef __APPLE__
    if (entry.path().extension() != ".dylib")
      continue;
#else
    if (entry.path().extension() != ".so")
      continue;
#endif
#endif

    std::cout << GRAY << "[server]: loading plugin " << entry.path() << RESET << std::endl;

#ifdef _WIN32

    HMODULE handle = LoadLibraryA(entry.path().string().c_str());
    if (!handle) {
      std::cerr << RED << "failed to load library\n" << RESET;
      continue;
    }

    auto setup = (setup_fn)GetProcAddress(handle, "setup");

#else

    void* handle = dlopen(entry.path().c_str(), RTLD_NOW);
    if (!handle) {
      std::cerr << RED << dlerror() << RESET << std::endl;
      continue;
    }

    auto setup = (setup_fn)dlsym(handle, "setup");

#endif

    if (!setup) {
      std::cerr << YELLOW
                << "[server]: setup() not found in "
                << entry.path()
                << RESET << std::endl;
      continue;
    }

    int32_t r = setup(L);

    std::cout << "[server]: plugin returned " << r << std::endl;
  }
}