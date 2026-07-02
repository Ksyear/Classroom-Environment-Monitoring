# 강의실 환경 모니터링

## 프로젝트 개요
강의실 환경 데이터를 수집하고 데이터베이스에 저장하는 IoT 기반 프로젝트<br>
Raspberry Pi 4 + Ubuntu Server에서 C++ 수집 데몬이 온습도와 공기 질을 측정해 PostgreSQL에 적재하고, Grafana로 실시간 시각화

---

## 사용 센서
1. **온습도 센서**: DHT22
   - 온도와 습도를 측정 (단선 시리얼, 커널 IIO 드라이버로 읽기)
2. **미세먼지 센서**: PMS7003
   - PM2.5, PM10 농도 측정 (UART 9600 8N1, 32바이트 프레임)

---

## 시스템 구성
- **하드웨어**: Raspberry Pi 4, DHT22(GPIO4), PMS7003(UART)
- **OS**: Ubuntu Server 24.04 LTS (arm64)
- **소프트웨어**: C++20, CMake, libpqxx
- **데이터 저장**: PostgreSQL
- **시각화**: Grafana (N5-504 / 506 / 511 호실별 대시보드)

센서에서 수집한 데이터는 C++ 데몬(systemd 서비스)이 5분 주기로 PostgreSQL에 저장

---

## 빌드 및 실행

```bash
# 의존성 설치 (Ubuntu 24.04)
sudo apt install -y build-essential cmake pkg-config libpqxx-dev libpq-dev

# 빌드
cmake -B build && cmake --build build

# DB 연결 확인
DB_URL='postgresql://USER:PASSWORD@HOST:PORT/DBNAME' ./build/db_test

# 수집 데몬 실행 (ROOM_ID, ROOM_NAME, PMS_PORT는 선택)
DB_URL='postgresql://...' ROOM_ID=1 ROOM_NAME=504 ./build/classroom_monitor
```

상시 실행은 `deploy/classroom-monitor.service` 참고 (systemd 등록·자동 재시작)

센서 배선·OS 설정은 [notes/Linux 설정.md](notes/Linux%20설정.md) 참고

---

## 저장소 구조

```
├── src/            # C++ 소스 (main.cpp: 수집 데몬, db_test.cpp: DB 연결 확인)
├── deploy/         # systemd 유닛, 환경 변수 예시
├── notes/          # 공부 자료 (환경 설정, 센서·통신, DB, 코드, Grafana)
├── blog/           # notes 기반 기술 블로그 시리즈 (5편)
├── legacy/         # 이전 버전 자료 보관
├── 이미지/          # 문서 첨부 이미지
└── CMakeLists.txt
```

---

## 기능
- 강의실 온도 및 습도 모니터링
- 강의실 공기질(PM2.5, PM10) 모니터링 — 프레임 체크섬 검증 포함
- 수집 데이터 PostgreSQL 저장 (5분 주기, 실패 시 자동 재시도·재연결)
- Grafana 대시보드를 통한 실시간·이력 환경 분석
