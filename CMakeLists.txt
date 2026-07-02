cmake_minimum_required(VERSION 3.22)
project(classroom_monitor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Ubuntu: sudo apt install libpqxx-dev libpq-dev pkg-config
find_package(PkgConfig REQUIRED)
pkg_check_modules(PQXX REQUIRED IMPORTED_TARGET libpqxx)

add_executable(classroom_monitor
  src/main.cpp
  src/runtime.cpp
  src/dht22.cpp
  src/pms7003.cpp
  src/sensor_db.cpp
)
target_link_libraries(classroom_monitor PRIVATE PkgConfig::PQXX)
target_compile_options(classroom_monitor PRIVATE -Wall -Wextra)

add_executable(db_test src/db_test.cpp)
target_link_libraries(db_test PRIVATE PkgConfig::PQXX)
target_compile_options(db_test PRIVATE -Wall -Wextra)

install(TARGETS classroom_monitor db_test RUNTIME DESTINATION bin)
