#include <any>
#include <mutex>
#include <vector>
#include <deque>
#include <memory>
#include <thread>
#include <chrono>
#include <lua.hpp>
#include <iostream>
#include <functional>
#include <unordered_map>
#include <condition_variable>

#include "../luax/lib.hpp"
#include "../luax/singleton.hpp"

struct Thread {

  lua_State* state = nullptr;

  std::thread handle;
  std::mutex mutex;
  std::condition_variable cv;

  std::deque<std::function<void()>> tasks;

  bool running = true;

  Thread() {

    state = luaL_newstate();
    luaL_openlibs(state);

    auto& libraries =
      luax::Singleton::get_singleton<std::vector<luax::LuaxLibrary*>>();

    for (const auto& lib : libraries)
      lib->install(state);

    handle = std::thread([this]() {

      while (true) {

        std::function<void()> task;

        {
          std::unique_lock<std::mutex> lock(mutex);

          cv.wait(lock, [this]{
            return !tasks.empty() || !running;
          });

          if (!running && tasks.empty())
            return;

          task = std::move(tasks.front());
          tasks.pop_front();
        }

        try {
          task();
        }
        catch (const std::exception& e) {
          std::cerr << "[server.thread] task exception: "
                    << e.what() << std::endl;
        }
      }

    });
  }

  void run(const std::function<void()> &func) {

    {
      std::lock_guard<std::mutex> lock(mutex);
      tasks.push_back(func);
    }

    cv.notify_one();
  }

  void join_tasks() {

    while (true) {

      std::unique_lock<std::mutex> lock(mutex);

      if (tasks.empty())
        break;

      lock.unlock();

      std::this_thread::sleep_for(
        std::chrono::milliseconds(1)
      );
    }
  }

  ~Thread() {

    {
      std::lock_guard<std::mutex> lock(mutex);
      running = false;
    }

    cv.notify_all();

    if (handle.joinable())
      handle.join();

    if (state)
      lua_close(state);
  }
};

static std::unordered_map<unsigned int, std::unique_ptr<Thread>> thread_map;
static std::vector<unsigned int> free_ids;
static unsigned int pos = 0;

static unsigned int lnew() {
  unsigned int id;

  if (!free_ids.empty()) {
    id = free_ids.back();
    free_ids.pop_back();
  }
  else {
    id = pos++;
  }

  thread_map[id] = std::make_unique<Thread>();

  return id;
}

static void ldo(unsigned int id, const std::string& src, bool file) {

  if (!thread_map.contains(id)) {
    std::cerr << RED << "[server.threadLib]: touching uninitialized thread!" << RESET << std::endl;
    throw std::bad_function_call();
  }

  Thread* thread = thread_map[id].get();

  thread->run([thread, src, file]() {

    int status;

    if (file)
      status = luaL_dofile(thread->state, src.c_str());
    else
      status = luaL_dostring(thread->state, src.c_str());

    if (status != LUA_OK) {

      std::cerr << lua_tostring(thread->state, -1) << std::endl;

      lua_pop(thread->state, 1);
    }

  });
}

static void ljoin(unsigned int id) {

  if (!thread_map.contains(id)) {
    std::cerr << RED << "[server.threadLib]: touching uninitialized thread!" << RESET << std::endl;
    throw std::bad_function_call();
  }

  thread_map[id]->join_tasks();
}

static void ldestroy(unsigned int id) {
  if (!thread_map.contains(id))
    return;

  thread_map.erase(id);

  free_ids.push_back(id);
}

namespace {
  luax::LuaxLibrary lib("Thread");
  auto _ = lib.bind<lnew>("new");
  auto __ = lib.bind<ldo>("dos");
  auto ___ = lib.bind<ljoin>("join");
  auto ____ = lib.bind<ldestroy>("destroy");
}