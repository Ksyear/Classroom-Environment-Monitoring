// PostgreSQL 연결 확인용 테스트
// 실행: DB_URL='postgresql://user:pw@host:port/dbname' ./build/db_test

#include <cstdlib>
#include <iostream>
#include <string>

#include <pqxx/pqxx>

int main() {
  const char* db_url = std::getenv("DB_URL");
  if (db_url == nullptr) {
    std::cerr << "DB_URL environment variable is not set\n";
    return EXIT_FAILURE;
  }

  try {
    pqxx::connection conn{db_url};
    pqxx::nontransaction tx{conn};
    const auto version = tx.query_value<std::string>("SELECT version()");
    std::cout << "PostgreSQL Database version: " << version << '\n';
  } catch (const std::exception& e) {
    std::cerr << "Database Error: " << e.what() << '\n';
    return EXIT_FAILURE;
  }

  // pqxx::connection은 RAII로 스코프를 벗어나며 자동 종료된다
  std::cout << "PostgreSQL connection closed.\n";
  return EXIT_SUCCESS;
}
