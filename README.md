# 강의실 환경 모니터링

## 프로젝트 개요
강의실 환경 데이터를 수집하고 데이터베이스에 저장하는 IoT 기반 프로젝트<br>
Raspberry Pi 4 + Ubuntu Server에서 C++ 수집 데몬이 온습도와 공기 질을 측정해 PostgreSQL에 적재하고, Grafana로 실시간 시각화

```
DHT22 ─┐
       ├─→ classroom_monitor(C++ 데몬) ─→ PostgreSQL(같은 Pi, 127.0.0.1) ─→ Grafana(LAN 조회)
PMS7003┘
```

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
- **데이터 저장**: PostgreSQL (수집 데몬과 같은 Pi에서 서버 구동)
- **시각화**: Grafana (N5-504 / 506 / 511 호실별 대시보드)

센서에서 수집한 데이터는 C++ 데몬(systemd 서비스)이 5분 주기로 PostgreSQL에 저장

---

## 하드웨어 연결 (배선)

### DHT22 — GPIO4

| DHT22 핀 | Raspberry Pi 4 (물리 핀) |
|---|---|
| VCC | 3.3V (1번) |
| DATA | GPIO4 (7번) |
| GND | GND (9번) |

- DATA–VCC 사이 10kΩ 풀업 저항 필요 (3핀 모듈형 보드는 내장되어 있어 생략)

### PMS7003 — UART

| PMS7003 핀 | Raspberry Pi 4 (물리 핀) |
|---|---|
| VCC | 5V (2번) |
| GND | GND (6번) |
| TX | RXD / GPIO15 (10번) |
| RX | TXD / GPIO14 (8번) |

- 센서 TX ↔ Pi RX, 센서 RX ↔ Pi TX **교차 연결**
- PMS7003은 전원만 5V이고 UART 로직 레벨은 3.3V라 레벨 시프터 없이 직결 가능

### OS 설정 (`/boot/firmware/config.txt` 맨 아래에 추가)

```
dtoverlay=dht11,gpiopin=4

[all]
dtoverlay=disable-bt
enable_uart=1
```

- `dht11` 오버레이는 DHT11/DHT22 공용 — 커널이 µs 타이밍을 처리하고 사용자 코드는 sysfs만 읽음
- Pi 4는 하드웨어 UART(PL011)가 기본적으로 블루투스에 배정되므로 `disable-bt`로 GPIO14/15에 확보 (`/dev/ttyAMA0` 생성)
- `/boot/firmware/cmdline.txt`에서 `console=serial0,115200` 제거 (시리얼 콘솔과 센서 데이터 충돌 방지)
- 실행 계정을 dialout 그룹에 추가 후 재부팅: `sudo usermod -aG dialout $USER`

---

## DB 서버 구축 (Raspberry Pi 4)

수집 데몬이 도는 Pi 자체를 PostgreSQL 서버로 설정한다. `server/setup_postgres.sh`가
설치 → 계정·DB 생성 → 스키마 적용(`server/schema.sql`) → LAN 접속 허용까지 한 번에 수행:

```bash
DB_PASSWORD='비밀번호' sudo -E ./server/setup_postgres.sh
```

- 기본값: DB `classroom`, 계정 `monitor` (환경 변수 `DB_NAME`, `DB_USER`, `LAN_CIDR`로 변경 가능)
- 생성 테이블: `lecture_room`(강의실), `sensor`(센서), `sensor_data`(측정 데이터) + 호실별 초기 데이터
- 여러 번 실행해도 안전하며 기존 데이터는 건드리지 않음
- 데몬은 같은 Pi의 `127.0.0.1:5432`로 적재하고, Grafana 등 외부 클라이언트는 LAN 대역에서 조회

---

## 빌드 및 실행

```bash
# 의존성 설치 (Ubuntu 24.04)
sudo apt install -y build-essential cmake pkg-config libpqxx-dev libpq-dev

# 빌드
cmake -B build && cmake --build build

# DB 연결 확인
DB_URL='postgresql://monitor:비밀번호@127.0.0.1:5432/classroom' ./build/db_test

# 수집 데몬 실행 (ROOM_ID, ROOM_NAME, PMS_PORT는 선택)
DB_URL='postgresql://monitor:비밀번호@127.0.0.1:5432/classroom' ROOM_ID=1 ROOM_NAME=504 ./build/classroom_monitor
```

---

## 상시 실행 (systemd)

`/etc/systemd/system/classroom-monitor.service`:

```ini
[Unit]
Description=Classroom environment collector (DHT22 + PMS7003)
After=network-online.target postgresql.service
Wants=network-online.target

[Service]
Type=simple
ExecStart=/usr/local/bin/classroom_monitor
EnvironmentFile=/etc/classroom-monitor.env
Restart=always
RestartSec=10
SupplementaryGroups=dialout

[Install]
WantedBy=multi-user.target
```

`/etc/classroom-monitor.env` (권한 600, 비밀번호를 저장소에 커밋하지 말 것):

```
DB_URL=postgresql://monitor:비밀번호@127.0.0.1:5432/classroom
ROOM_ID=1
ROOM_NAME=504
PMS_PORT=/dev/ttyAMA0
```

```bash
sudo cmake --install build          # /usr/local/bin에 바이너리 설치
sudo systemctl daemon-reload
sudo systemctl enable --now classroom-monitor
journalctl -u classroom-monitor -f  # 로그 확인
```

---

## 저장소 구조

```
├── src/                    # C++ 소스 (기능별 .h/.cpp 분리)
│   ├── main.cpp            #   진입점 — 시그널 처리, 수집·적재 루프
│   ├── runtime.h/.cpp      #   공통 런타임 — 종료 플래그, 대기, 환경 변수
│   ├── dht22.h/.cpp        #   DHT22 온·습도 (커널 IIO sysfs)
│   ├── pms7003.h/.cpp      #   PMS7003 미세먼지 (UART 프레임 파싱·체크섬)
│   ├── sensor_db.h/.cpp    #   PostgreSQL 적재 (libpqxx, 재연결)
│   └── db_test.cpp         #   DB 연결 확인 도구
├── server/                 # Pi를 PostgreSQL 서버로 설정
│   ├── setup_postgres.sh   #   설치·계정·스키마·LAN 접속 자동 설정
│   └── schema.sql          #   테이블 정의 + 초기 데이터
└── CMakeLists.txt
```

---

## 기능
- 강의실 온도 및 습도 모니터링
- 강의실 공기질(PM2.5, PM10) 모니터링 — 프레임 체크섬 검증 포함
- 수집 데이터 PostgreSQL 저장 (5분 주기, 실패 시 자동 재시도·재연결)
- Grafana 대시보드를 통한 실시간·이력 환경 분석
