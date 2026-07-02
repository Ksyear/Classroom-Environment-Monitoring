// 데몬 공통 런타임 — 종료 플래그, 인터럽트 가능한 대기, 환경 변수 읽기
#pragma once

#include <atomic>
#include <chrono>
#include <string>

namespace monitor {

// SIGINT/SIGTERM 핸들러가 false로 바꾸는 전역 실행 플래그
extern std::atomic<bool> g_running;

// 종료 신호에 즉시 반응할 수 있게 1초 단위로 쪼개어 잔다
void interruptible_sleep(std::chrono::seconds total);

// 환경 변수 값, 없으면 기본값
std::string env_or(const char* name, std::string fallback);

}  // namespace monitor
