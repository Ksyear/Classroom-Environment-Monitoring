#include "runtime.h"

#include <cstdlib>
#include <thread>
#include <utility>

using namespace std::chrono_literals;

namespace monitor {

std::atomic<bool> g_running{true};

void interruptible_sleep(std::chrono::seconds total) {
  for (auto waited = 0s; waited < total && g_running; waited += 1s) {
    std::this_thread::sleep_for(1s);
  }
}

std::string env_or(const char* name, std::string fallback) {
  const char* value = std::getenv(name);
  return value ? std::string{value} : std::move(fallback);
}

}  // namespace monitor
