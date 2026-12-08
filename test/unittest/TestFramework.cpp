#include "TestFramework.h"

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace ts::test {

namespace {

struct Case {
  std::string suite;
  std::string name;
  void (*body)() = nullptr;
  Factory factory = nullptr;
};

std::vector<Case>& Cases() {
  static std::vector<Case> cases;
  return cases;
}

int& Failures() {
  static int failures = 0;
  return failures;
}

std::ostringstream& CaptureBuffer() {
  static std::ostringstream buffer;
  return buffer;
}

}  // namespace

Failure::Failure(const char* file, int line, bool fatal, bool active)
  : file(file), line(line), fatal(fatal), active(active) {}

Failure::Failure(Failure&& other) noexcept
  : stream(std::move(other.stream)),
    file(other.file),
    line(other.line),
    fatal(other.fatal),
    active(other.active) {
  other.active = false;
}

Failure::~Failure() noexcept(false) {
  if (!active) {
    return;
  }
  const std::string detail = stream.str();
  std::fprintf(stderr, "%s:%d: 失败: %s\n", file, line, detail.c_str());
  Failures() += 1;
  if (fatal) {
    throw Abort{};
  }
}

void Register(const char* suite, const char* name, void (*body)()) {
  Cases().push_back(Case{suite, name, body, nullptr});
}

void RegisterFixture(const char* suite, const char* name, Factory factory) {
  Cases().push_back(Case{suite, name, nullptr, factory});
}

namespace {
std::streambuf*& SavedBuffer() {
  static std::streambuf* buffer = nullptr;
  return buffer;
}
}  // namespace

void CaptureStdout() {
  CaptureBuffer().str("");
  CaptureBuffer().clear();
  SavedBuffer() = std::cout.rdbuf(CaptureBuffer().rdbuf());
}

std::string GetCapturedStdout() {
  if (SavedBuffer() != nullptr) {
    std::cout.rdbuf(SavedBuffer());
    SavedBuffer() = nullptr;
  }
  return CaptureBuffer().str();
}

int RunAll() {
  int passed = 0;
  const auto cases = Cases();
  std::printf("[==========] 共 %zu 个用例\n", cases.size());
  for (const auto& item : cases) {
    const std::string label = item.suite + "." + item.name;
    if (item.factory != nullptr) {
      Test* test = item.factory();
      try {
        test->SetUp();
        test->Body();
        test->TearDown();
        passed += 1;
        std::printf("[  PASSED  ] %s\n", label.c_str());
      } catch (const Abort&) {
        std::printf("[  FAILED  ] %s\n", label.c_str());
      } catch (const std::exception& error) {
        std::fprintf(stderr, "%s: 未捕获异常: %s\n", label.c_str(), error.what());
        std::printf("[  FAILED  ] %s\n", label.c_str());
      }
      delete test;
      continue;
    }
    try {
      item.body();
      passed += 1;
      std::printf("[  PASSED  ] %s\n", label.c_str());
    } catch (const Abort&) {
      std::printf("[  FAILED  ] %s\n", label.c_str());
    } catch (const std::exception& error) {
      std::fprintf(stderr, "%s: 未捕获异常: %s\n", label.c_str(), error.what());
      std::printf("[  FAILED  ] %s\n", label.c_str());
    }
  }
  std::printf(
    "[==========] %d/%zu 通过\n", passed, cases.size()
  );
  return Failures() == 0 ? 0 : 1;
}

}  // namespace ts::test

int main() { return ts::test::RunAll(); }
