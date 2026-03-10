#pragma once

#include "dispatcher.hpp"

namespace luax {

template <auto F> void bind(lua_State *L, const char *name) {
  lua_pushcfunction(L, dispatch<F>);
  lua_setglobal(L, name);
}

} // namespace luax
