#include "../linet.hpp"
#include "../luax/lib.hpp"
#include <string>

static bool isInit = false;

bool ldownload(std::string url, std::string file) {
  if (!isInit) {
    auto _ = luax::Downloader();
    isInit = true;
  }

  try {
    return luax::Downloader::download(url, file);
  } catch (const std::exception& e) {
    return false;
  }
}

namespace {
  luax::LuaxLibrary lib("Net");
  auto _ = lib.bind<ldownload>("download");
}