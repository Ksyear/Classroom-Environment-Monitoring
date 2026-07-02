#include "pms7003.h"

#include <iostream>
#include <numeric>
#include <utility>

#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

#include "runtime.h"

namespace monitor {

Pms7003::Pms7003(std::string port) : port_{std::move(port)} { open_port(); }

Pms7003::~Pms7003() { close_port(); }

bool Pms7003::open_port() {
  close_port();
  fd_ = ::open(port_.c_str(), O_RDONLY | O_NOCTTY);
  if (fd_ < 0) {
    std::cerr << "UART connection failed: " << port_ << '\n';
    return false;
  }

  termios tty{};
  if (::tcgetattr(fd_, &tty) != 0) {
    close_port();
    return false;
  }
  ::cfmakeraw(&tty);                    // 원시 모드: 바이트 그대로 수신
  ::cfsetispeed(&tty, B9600);
  ::cfsetospeed(&tty, B9600);
  tty.c_cflag |= (CLOCAL | CREAD);      // 8N1은 cfmakeraw 기본값
  tty.c_cc[VMIN] = 0;
  tty.c_cc[VTIME] = 10;                 // read() 최대 1초 대기
  if (::tcsetattr(fd_, TCSANOW, &tty) != 0) {
    close_port();
    return false;
  }
  ::tcflush(fd_, TCIFLUSH);
  std::cout << "UART connection successful!\n";
  return true;
}

std::optional<PmReading> Pms7003::read() {
  if (!is_open()) {
    return std::nullopt;
  }
  ::tcflush(fd_, TCIFLUSH);  // 밀린 프레임 제거 후 최신 프레임 수신

  std::array<std::uint8_t, kFrameSize> frame{};
  if (!sync_and_fill(frame)) {
    return std::nullopt;
  }
  if (!verify_checksum(frame)) {
    std::cerr << "PM Sensor reading error: checksum mismatch\n";
    return std::nullopt;
  }

  // 빅 엔디언 16비트 워드 조립
  const auto word = [&frame](std::size_t i) {
    return (static_cast<int>(frame[i]) << 8) | frame[i + 1];
  };
  return PmReading{word(12), word(14)};  // 대기 환경 기준 PM2.5, PM10
}

void Pms7003::close_port() {
  if (fd_ >= 0) {
    ::close(fd_);
    fd_ = -1;
  }
}

bool Pms7003::read_exact(std::uint8_t* buf, std::size_t n) const {
  std::size_t got = 0;
  while (got < n && g_running) {
    const auto r = ::read(fd_, buf + got, n - got);
    if (r <= 0) {  // 0: 타임아웃, 음수: 오류
      return false;
    }
    got += static_cast<std::size_t>(r);
  }
  return got == n;
}

bool Pms7003::sync_and_fill(std::array<std::uint8_t, kFrameSize>& frame) const {
  for (std::size_t skipped = 0; skipped < kFrameSize * 2; ++skipped) {
    std::uint8_t byte{};
    if (!read_exact(&byte, 1)) {
      return false;
    }
    if (byte != 0x42) {
      continue;
    }
    if (!read_exact(&byte, 1) || byte != 0x4D) {
      continue;
    }
    frame[0] = 0x42;
    frame[1] = 0x4D;
    return read_exact(frame.data() + 2, kFrameSize - 2);
  }
  return false;
}

bool Pms7003::verify_checksum(const std::array<std::uint8_t, kFrameSize>& f) {
  const int expected = (static_cast<int>(f[30]) << 8) | f[31];
  const int actual = std::accumulate(f.begin(), f.end() - 2, 0);
  return expected == actual;
}

}  // namespace monitor
