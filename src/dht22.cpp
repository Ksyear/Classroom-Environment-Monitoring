#include "dht22.h"

#include <fstream>
#include <iostream>
#include <system_error>

namespace fs = std::filesystem;

namespace monitor {

Dht22::Dht22() : device_dir_{find_device()} {
  if (device_dir_.empty()) {
    std::cerr << "DHT22: IIO humidity device not found (dtoverlay=dht11 설정 확인)\n";
  } else {
    std::cout << "DHT22: using " << device_dir_.string() << '\n';
  }
}

std::optional<DhtReading> Dht22::read() const {
  if (!ok()) {
    return std::nullopt;
  }
  const auto temp = read_milli(device_dir_ / "in_temp_input");
  const auto hum = read_milli(device_dir_ / "in_humidityrelative_input");
  if (!temp || !hum) {
    return std::nullopt;
  }
  return DhtReading{*temp / 1000.0, *hum / 1000.0};  // 밀리 단위 → 실수
}

fs::path Dht22::find_device() {
  const fs::path root{"/sys/bus/iio/devices"};
  std::error_code ec;
  if (!fs::exists(root, ec)) {
    return {};
  }
  for (const auto& entry : fs::directory_iterator{root, ec}) {
    if (fs::exists(entry.path() / "in_humidityrelative_input", ec)) {
      return entry.path();
    }
  }
  return {};
}

std::optional<long> Dht22::read_milli(const fs::path& file) {
  std::ifstream in{file};
  long value{};
  if (in >> value) {
    return value;
  }
  return std::nullopt;
}

}  // namespace monitor
