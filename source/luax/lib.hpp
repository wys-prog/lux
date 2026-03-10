#pragma once

#include <string>
#include <memory>
#include <lua.hpp>
#include <iostream>
#include <functional>
#include <unordered_map>

#include "../colors.h"
#include "lunilv.hpp"
#include "singleton.hpp"
#include "dispatcher.hpp"

namespace luax {
  struct LuaFDebug {
    std::string name;
    size_t args;
  };

  class LuaxLibrary {
  private:
    std::unordered_map<std::string, lua_CFunction> functions;
    std::vector<LuaFDebug> debug;
    std::string libname;

  public:
    inline LuaxLibrary(const std::string &lname) : libname(lname) {
      Singleton::get_singleton<std::vector<LuaxLibrary*>>().emplace_back(this);
    }
    
    inline void install(lua_State *L) {
      std::cout << GRAY << "[server.libraries]: installing library " << libname << " ... " << RESET << std::flush;
      
      lua_newtable(L);
      for (const auto &[K, V] : functions) {
        lua_pushcfunction(L, V);
        lua_setfield(L, -2, K.c_str());
      }

      lua_setglobal(L, libname.c_str());
      std::cout << BLUE << "ok" << RESET << std::endl;
    }

    template <auto F> 
    inline empty_type_nil bind(const std::string &name) {
      functions[name] = dispatch<F>;
      debug.push_back(LuaFDebug{
        .name = name,
        .args = function_traits<decltype(F)>::arity,
      });

      return {};
    }

    inline void dump(std::ostream& out) {
      std::cout << GRAY << "[server.libraries]: generating library glue for " << libname << " ... " << RESET << std::flush;
      out << "-- lib " << libname << "\n";
      out << libname << " = " << libname << " or {}\n\n";

      for (const auto &func : debug) {
        out << libname << '.' << func.name << " = " << libname << '.' << func.name << " or function (";
        for (size_t i = 0; i < func.args; i++) {
          out << "arg" << i;
          if (i + 1 < func.args) out << ", ";
        }
        out << ") end" << std::endl;
      }

      std::cout << BLUE << "ok" << RESET << std::endl;
    }
  };
}