#include <lua.hpp>
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>

#include "lc.hpp"
#include "plugin.hpp"
#include "luax/lib.hpp"
#include "luax/singleton.hpp"

#define RESET   "\033[0m"

#define BLACK   "\033[30m"
#define RED     "\033[31m"
#define GREEN   "\033[32m"
#define YELLOW  "\033[33m"
#define BLUE    "\033[34m"
#define MAGENTA "\033[35m"
#define CYAN    "\033[36m"
#define WHITE   "\033[37m"
#define GRAY    "\033[90m"

namespace fs = std::filesystem;

void execute(lua_State* L, const fs::path& in, const fs::path &src) {
  for (const auto& entry : fs::directory_iterator(in)) {
    if (entry.is_regular_file() && entry.path().extension() == ".luac") {

      auto srcfile = src / entry.path().stem();
      srcfile += ".lua";

      if (!fs::exists(srcfile)) {
        std::cerr << YELLOW << "[server]: removing file "
                  << entry.path() << " source file not found!"
                  << RESET << std::endl;

        fs::remove(entry.path());
      }
      else {
        if (luaL_dofile(L, entry.path().c_str()) != LUA_OK) {
          std::cerr << RED << "[server]: failed to load cache file "
                    << entry.path() << RESET << std::endl;

          std::cerr << "[server.mainThread]: "
                    << lua_tostring(L, -1)
                    << " (aborted)" << std::endl;

          std::abort();
        }
      }
    }
  }
}

void dolibs(lua_State *L, const fs::path &basedir) {
  std::ofstream glue(basedir / "luaxg.lua");
  auto& libraries = luax::Singleton::get_singleton<std::vector<luax::LuaxLibrary*>>();
  for (const auto &lib : libraries) {
    lib->install(L);
    lib->dump(glue);
  }
}

int main(int argc, char** argv) {
  std::cout << "[server]: starting server ..." << std::endl;

  fs::path basedir = fs::current_path();
  for (int i = 1; i < argc; i++) {
    if (fs::is_directory(argv[i])) basedir = argv[i];
  }

  auto bindir = basedir / "bin";

  if (!lua_compiler::compile_directory(argv[0], basedir / "src", bindir)) {
    return 1;
  }

  lua_State* L = luaL_newstate();
  luaL_openlibs(L);
  dolibs(L, basedir);
  load_plugins(L, basedir / "libs");

  std::cout << GRAY << "[server]: launching main thread ..." << RESET << std::endl;
  try {
    execute(L, bindir, basedir / "src");
  } catch (const std::exception &e) {
    std::cerr << RED << "[server]: exception during execution, what():\t" << e.what() << " (aborted)" << RESET << std::endl;
    std::rethrow_exception(std::current_exception());
  }

  std::cout << RESET "[server]: execution finished (success)" << std::endl;
  return 0;
}