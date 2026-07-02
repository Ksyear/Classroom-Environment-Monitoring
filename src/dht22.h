// DHT22 온·습도 센서 — 커널 dht11 IIO 드라이버(sysfs)로 읽기
// 단선 프로토콜의 µs 타이밍은 커널이 처리하므로 사용자 코드는 sysfs 읽기만 한다.
// (config.txt: dtoverlay=dht11,gpiopin=4)
#pragma once

#include <filesystem>
#include <optional>

namespace monitor {

struct DhtReading {
  double temperature;  // °C
  double humidity;     // %RH
};

class Dht22 {
 public:
  Dht22();

  [[nodiscard]] bool ok() const { return !device_dir_.empty(); }

  // 센서 응답 실패 시 커널이 EIO를 돌려주므로 읽기는 자주 실패할 수 있다 → 호출부에서 재시도
  [[nodiscard]] std::optional<DhtReading> read() const;

 private:
  static std::filesystem::path find_device();
  static std::optional<long> read_milli(const std::filesystem::path& file);

  std::filesystem::path device_dir_;
};

}  // namespace monitor
