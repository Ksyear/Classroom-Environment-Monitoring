#!/usr/bin/env bash
# 라즈베리파이 4(Ubuntu Server 24.04)를 PostgreSQL 서버로 설정
#
# 같은 Pi에서 도는 수집 데몬(classroom_monitor)이 127.0.0.1로 적재하고,
# 외부(Grafana, DBeaver 등)에서는 지정한 LAN 대역에서 조회할 수 있게 구성한다.
#
# 사용법 (Pi에서 실행):
#   DB_PASSWORD='비밀번호' sudo -E ./server/setup_postgres.sh
#
# 조정 가능한 환경 변수:
#   DB_NAME     데이터베이스 이름   (기본: classroom)
#   DB_USER     접속 계정           (기본: monitor)
#   DB_PASSWORD 접속 비밀번호       (필수, 기본값 없음)
#   LAN_CIDR    외부 접속 허용 대역 (기본: 192.168.0.0/16)
#
# 여러 번 실행해도 안전(idempotent). 기존 데이터는 삭제하지 않는다.

set -euo pipefail

DB_NAME="${DB_NAME:-classroom}"
DB_USER="${DB_USER:-monitor}"
DB_PASSWORD="${DB_PASSWORD:?DB_PASSWORD 환경 변수를 설정하세요 (예: DB_PASSWORD='...' sudo -E $0)}"
LAN_CIDR="${LAN_CIDR:-192.168.0.0/16}"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

if [[ $(id -u) -ne 0 ]]; then
  echo "root 권한이 필요합니다: DB_PASSWORD='...' sudo -E $0" >&2
  exit 1
fi

echo "[1/6] PostgreSQL 설치"
if ! command -v psql >/dev/null 2>&1; then
  apt-get update
  apt-get install -y postgresql
fi
systemctl enable --now postgresql

echo "[2/6] 계정·데이터베이스 생성: ${DB_USER} / ${DB_NAME}"
if ! sudo -u postgres psql -tAc "SELECT 1 FROM pg_roles WHERE rolname='${DB_USER}'" | grep -q 1; then
  sudo -u postgres psql -v ON_ERROR_STOP=1 \
    -c "CREATE ROLE ${DB_USER} LOGIN PASSWORD '${DB_PASSWORD}'"
else
  # 이미 있으면 비밀번호만 갱신
  sudo -u postgres psql -v ON_ERROR_STOP=1 \
    -c "ALTER ROLE ${DB_USER} WITH LOGIN PASSWORD '${DB_PASSWORD}'"
fi
if ! sudo -u postgres psql -tAc "SELECT 1 FROM pg_database WHERE datname='${DB_NAME}'" | grep -q 1; then
  sudo -u postgres createdb -O "${DB_USER}" "${DB_NAME}"
fi

echo "[3/6] 스키마 적용: schema.sql"
# DB_USER로 직접 적용해 테이블 소유권을 수집 계정에 부여 (localhost 비밀번호 인증 검증 겸용)
PGPASSWORD="${DB_PASSWORD}" psql -h 127.0.0.1 -U "${DB_USER}" -d "${DB_NAME}" \
  -v ON_ERROR_STOP=1 -f "${SCRIPT_DIR}/schema.sql"

echo "[4/6] 외부 접속 허용: listen_addresses = '*'"
sudo -u postgres psql -v ON_ERROR_STOP=1 -c "ALTER SYSTEM SET listen_addresses = '*'"

echo "[5/6] pg_hba.conf에 LAN 접속 규칙 추가: ${LAN_CIDR}"
HBA_FILE="$(sudo -u postgres psql -tAc 'SHOW hba_file')"
HBA_RULE="host ${DB_NAME} ${DB_USER} ${LAN_CIDR} scram-sha-256"
if ! grep -qE "^host\s+${DB_NAME}\s+${DB_USER}\s+${LAN_CIDR//\//\\/}" "${HBA_FILE}"; then
  {
    echo ""
    echo "# classroom_monitor: LAN에서 Grafana/클라이언트 조회 허용"
    echo "${HBA_RULE}"
  } >> "${HBA_FILE}"
fi

echo "[6/6] PostgreSQL 재시작"
systemctl restart postgresql

# ufw 방화벽이 켜져 있으면 5432 포트 허용
if command -v ufw >/dev/null 2>&1 && ufw status | grep -q "Status: active"; then
  ufw allow from "${LAN_CIDR}" to any port 5432 proto tcp
  echo "ufw: ${LAN_CIDR} → 5432/tcp 허용"
fi

PI_IP="$(hostname -I | awk '{print $1}')"
cat <<EOF

설정 완료!

  수집 데몬(같은 Pi)용 DB_URL:
    postgresql://${DB_USER}:비밀번호@127.0.0.1:5432/${DB_NAME}

  외부(Grafana 등)에서 접속:
    호스트 ${PI_IP}, 포트 5432, DB ${DB_NAME}, 계정 ${DB_USER}

  연결 확인:
    DB_URL='postgresql://${DB_USER}:비밀번호@127.0.0.1:5432/${DB_NAME}' ./build/db_test
EOF
