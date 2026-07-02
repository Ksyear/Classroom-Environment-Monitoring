// 강의실 환경 데이터 수집 데몬 (Ubuntu Server / Raspberry Pi 4)
//
// DHT22  : 커널 dht11 IIO 드라이버(sysfs)로 온·습도 읽기      → dht22.h
// PMS7003: UART(/dev/ttyAMA0, 9600 8N1) 32바이트 프레임 파싱 → pms7003.h
// 저장   : PostgreSQL (libpqxx), 5분 주기 INSERT             → sensor_db.h
//
// 빌드: cmake -B build && cmake --build build
// 실행: DB_URL 환경 변수 필수 (예: postgresql://user:pw@host:port/dbname)

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <format>
#include <iostream>
#include <optional>
#include <string>
#include <utility>

#include "dht22.h"
#include "pms7003.h"
#include "runtime.h"
#include "sensor_db.h"

using namespace std::chrono_literals;
using namespace monitor;

namespace {

constexpr auto kMeasureInterval = 5min;  // 측정 주기
constexpr auto kRetryDelay = 2s;         // 센서 재시도 간격

}  // namespace

int main() {
  // 캡처 없는 람다는 함수 포인터로 변환되어 시그널 핸들러로 등록 가능
  std::signal(SIGINT, [](int) { g_running = false; });
  std::signal(SIGTERM, [](int) { g_running = false; });

  const auto db_url = env_or("DB_URL", "");
  if (db_url.empty()) {
    std::cerr << "DB_URL environment variable is not set\n";
    return EXIT_FAILURE;
  }
  const int room_id = std::stoi(env_or("ROOM_ID", "1"));
  const auto room_name = env_or("ROOM_NAME", "504");

  Dht22 dht;
  Pms7003 pms{env_or("PMS_PORT", "/dev/ttyAMA0")};
  SensorDb db{db_url, room_id, room_name};

  // 온·습도와 미세먼지가 모두 읽힐 때까지 재시도하는 람다
  const auto acquire = [&]() -> std::optional<std::pair<DhtReading, PmReading>> {
    while (g_running) {
      if (!pms.is_open()) {
        pms.open_port();
      }
      const auto d = dht.read();
      const auto p = pms.read();
      std::cout << std::format(
          "temp: {}, hum: {}, pm2_5: {}, pm10: {}\n",
          d ? std::format("{:.1f}", d->temperature) : "none",
          d ? std::format("{:.1f}", d->humidity) : "none",
          p ? std::to_string(p->pm2_5) : "none",
          p ? std::to_string(p->pm10) : "none");
      if (d && p) {
        return std::pair{*d, *p};
      }
      std::cout << "Retrying to read sensor data...\n";
      interruptible_sleep(kRetryDelay);
    }
    return std::nullopt;
  };

  while (g_running) {
    if (!db.is_open()) {
      db.connect();
    }
    if (const auto sample = acquire()) {
      const auto& [dht_value, pm_value] = *sample;
      if (!db.insert(dht_value, pm_value) && g_running) {
        // 삽입 실패 → 재연결 후 1회 재시도
        if (db.connect()) {
          db.insert(dht_value, pm_value);
        }
      }
    }
    std::cout << "---\n";
    interruptible_sleep(kMeasureInterval);
  }

  std::cout << "End\n";  // 포트·DB 연결은 소멸자(RAII)가 정리
  return EXIT_SUCCESS;
}
