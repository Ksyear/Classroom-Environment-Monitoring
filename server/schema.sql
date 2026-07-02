-- 강의실 환경 모니터링 스키마 (PostgreSQL)
-- 적용: setup_postgres.sh가 자동 실행 (수동: psql -d classroom -f schema.sql)
-- 여러 번 실행해도 안전하도록 IF NOT EXISTS / NOT EXISTS 가드 사용

-- 1) lecture_room — 강의실 정보
CREATE TABLE IF NOT EXISTS lecture_room (
    room_id   SERIAL PRIMARY KEY,
    room_name VARCHAR(20) NOT NULL,
    building  VARCHAR(20) NOT NULL,
    UNIQUE (building, room_name)
);

-- 2) sensor — 강의실에 설치된 센서 정보
CREATE TABLE IF NOT EXISTS sensor (
    sensor_id   SERIAL PRIMARY KEY,
    sensor_type VARCHAR(50) NOT NULL,
    sensor_name VARCHAR(20) NOT NULL,
    room_id     BIGINT,
    FOREIGN KEY (room_id) REFERENCES lecture_room(room_id)
);

-- 3) sensor_data — 측정 데이터 (수집 데몬이 5분 주기로 INSERT)
CREATE TABLE IF NOT EXISTS sensor_data (
    data_id     BIGSERIAL PRIMARY KEY,
    room_id     BIGINT NOT NULL,
    room_name   VARCHAR(20) NOT NULL,
    temperature REAL NOT NULL,
    humidity    REAL NOT NULL,
    pm2_5       BIGINT NOT NULL,
    pm10        BIGINT NOT NULL,
    timestamp   TIMESTAMP NOT NULL,
    CONSTRAINT fk_room_id
    FOREIGN KEY (room_id) REFERENCES lecture_room(room_id)
);

-- Grafana 호실별 시계열 조회용 인덱스
CREATE INDEX IF NOT EXISTS idx_sensor_data_room_time
    ON sensor_data (room_id, timestamp);

-- 초기 데이터: N5동 504 / 506 / 511호
INSERT INTO lecture_room (building, room_name)
VALUES ('N5', '504'),
       ('N5', '506'),
       ('N5', '511')
ON CONFLICT (building, room_name) DO NOTHING;

-- 호실마다 DHT22 + PMS7003 한 쌍 등록 (이미 등록된 조합은 건너뜀)
INSERT INTO sensor (sensor_type, sensor_name, room_id)
SELECT t.sensor_type, t.sensor_name, r.room_id
FROM lecture_room r
CROSS JOIN (VALUES
    ('Temperature and Humidity Sensor', 'DHT22'),
    ('Laser Dust Sensor / Particulate Matter Sensor', 'PMS7003')
) AS t(sensor_type, sensor_name)
WHERE NOT EXISTS (
    SELECT 1 FROM sensor s
    WHERE s.room_id = r.room_id AND s.sensor_name = t.sensor_name
);
