#include "sensor_db.h"

#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <utility>

namespace monitor {

SensorDb::SensorDb(std::string url, int room_id, std::string room_name)
    : url_{std::move(url)}, room_id_{room_id}, room_name_{std::move(room_name)} {}

bool SensorDb::connect() {
  try {
    conn_ = std::make_unique<pqxx::connection>(url_);
    std::cout << "Database connection successful!\n";
    return true;
  } catch (const std::exception& e) {
    std::cerr << "Database connection failed: " << e.what() << '\n';
    conn_.reset();
    return false;
  }
}

bool SensorDb::insert(const DhtReading& dht, const PmReading& pm) {
  if (!is_open()) {
    return false;
  }
  try {
    pqxx::work tx{*conn_};
    // exec_params: Ubuntu 24.04(libpqxx 7.8)까지 지원되는 API. 7.9+는 exec(query, params)로 대체 가능
    tx.exec_params(
        "INSERT INTO sensor_data"
        " (room_id, room_name, temperature, humidity, pm2_5, pm10, timestamp)"
        " VALUES ($1, $2, $3, $4, $5, $6, $7)",
        room_id_, room_name_, dht.temperature, dht.humidity, pm.pm2_5, pm.pm10,
        now_string());
    tx.commit();
    std::cout << "data has been successfully stored in the database.\n";
    return true;
  } catch (const std::exception& e) {
    std::cerr << "PostgreSQL error: " << e.what() << '\n';
    conn_.reset();  // 다음 주기에 재연결
    return false;
  }
}

std::string SensorDb::now_string() {
  const auto now = std::time(nullptr);
  std::tm tm{};
  ::localtime_r(&now, &tm);
  std::ostringstream os;
  os << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
  return os.str();
}

}  // namespace monitor
