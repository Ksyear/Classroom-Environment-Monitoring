// PostgreSQL 적재 — libpqxx, 연결 유지 + 실패 시 재연결
#pragma once

#include <memory>
#include <string>

#include <pqxx/pqxx>

#include "dht22.h"
#include "pms7003.h"

namespace monitor {

class SensorDb {
 public:
  SensorDb(std::string url, int room_id, std::string room_name);

  bool connect();

  [[nodiscard]] bool is_open() const { return conn_ && conn_->is_open(); }

  bool insert(const DhtReading& dht, const PmReading& pm);

 private:
  static std::string now_string();

  std::string url_;
  int room_id_;
  std::string room_name_;
  std::unique_ptr<pqxx::connection> conn_;
};

}  // namespace monitor
