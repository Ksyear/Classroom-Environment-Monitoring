// PMS7003 미세먼지 센서 — UART(9600 8N1), 액티브 모드 32바이트 프레임(0x42 0x4D 헤더)
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace monitor {

struct PmReading {
  int pm2_5;  // µg/m³ (대기 환경 기준)
  int pm10;   // µg/m³ (대기 환경 기준)
};

class Pms7003 {
 public:
  static constexpr std::size_t kFrameSize = 32;

  explicit Pms7003(std::string port);
  ~Pms7003();

  Pms7003(const Pms7003&) = delete;
  Pms7003& operator=(const Pms7003&) = delete;

  [[nodiscard]] bool is_open() const { return fd_ >= 0; }

  bool open_port();

  [[nodiscard]] std::optional<PmReading> read();

 private:
  void close_port();
  bool read_exact(std::uint8_t* buf, std::size_t n) const;

  // 스트림 중간에서 열어도 헤더(0x42 0x4D)를 찾아 프레임 경계를 맞춘다
  bool sync_and_fill(std::array<std::uint8_t, kFrameSize>& frame) const;

  // 체크섬 = 프레임 앞 30바이트의 합 (마지막 2바이트에 빅 엔디언으로 수록)
  static bool verify_checksum(const std::array<std::uint8_t, kFrameSize>& f);

  std::string port_;
  int fd_ = -1;
};

}  // namespace monitor
