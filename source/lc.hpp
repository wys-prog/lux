#pragma once

#include "lua/lua.hpp"
#include "colors.h"
#include <iostream>
#include <filesystem>
#include <fstream>
#include <string>

namespace lua_compiler {
namespace fs = std::filesystem;

struct Options {
  bool force = false;
  bool strip_debug = false;
};

inline int writer(lua_State *L, const void *p, size_t sz, void *ud) {
  auto *out = static_cast<std::ofstream *>(ud);
  out->write(reinterpret_cast<const char *>(p), sz);
  return 0;
}

inline bool needs_recompile(const fs::path &baseapp, const fs::path &input, const fs::path &output) {
  if (!fs::exists(output))
    return true;

  auto app_time = fs::last_write_time(baseapp);
  auto src_time = fs::last_write_time(input);
  auto out_time = fs::last_write_time(output);
  return std::max(src_time, app_time) > out_time;
}

inline bool compile_file(const fs::path &baseapp, const fs::path &input, const fs::path &output,
                         const Options &options = {}) {

  std::cout << GRAY << "[server.luaCompiler]: compiling file " << input << " ... "<< RESET << std::flush;
  if (!options.force && !needs_recompile(baseapp, input, output)) {
    std::cout << BLUE << "ok (used cache)" << RESET << std::endl;
    return true;
  }

  lua_State *L = luaL_newstate();
  if (!L)
    return false;

  if (luaL_loadfile(L, input.string().c_str()) != LUA_OK) {
    std::cout << RED << "error" << std::endl;
    std::cerr << RED "[server.luaCompiler]:" <<  lua_tostring(L, -1) << RESET << std::endl;
    lua_close(L);
    return false;
  }

  std::cout << BLUE << "ok" << RESET << std::endl;

  std::ofstream out(output, std::ios::binary);
  if (!out.is_open()) {
    lua_close(L);
    return false;
  }

  lua_dump(L, writer, &out, options.strip_debug ? 1 : 0);

  out.close();
  lua_close(L);

  return true;
}

inline bool compile_directory(const fs::path &baseapp,
                              const fs::path &source_dir,
                              const fs::path &output_dir,
                              const Options &options = {}) {
  if (!fs::exists(source_dir))
    return false;

  fs::create_directories(output_dir);

  for (auto &entry : fs::recursive_directory_iterator(source_dir)) {
    if (!entry.is_regular_file())
      continue;

    if (entry.path().extension() != ".lua")
      continue;

    auto rel = fs::relative(entry.path(), source_dir);
    auto out_path = output_dir / rel;

    out_path.replace_extension(".luac");

    fs::create_directories(out_path.parent_path());

    if (!compile_file(baseapp, entry.path(), out_path, options))
      return false;
  }

  return true;
}
} // namespace lua_compiler
