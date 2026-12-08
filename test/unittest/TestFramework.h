#ifndef TENSORSLOW_TESTFRAMEWORK_H
#define TENSORSLOW_TESTFRAMEWORK_H

// 自研极简测试框架（替代 googletest）。
//
// 理由：googletest 是 header-based 且自带 std 头，任何 `import std;` 的
// 翻译单元一旦包含它就会与 std 模块重定义。迁移到 C++ modules 后，
// 测试框架必须是"自己能模块化"的，所以这里只保留项目实际用到的能力。

#include <cmath>
#include <iosfwd>
#include <sstream>
#include <string>
#include <type_traits>

namespace ts::test {

// 单个测试用例的基类
class Test {
 public:
  virtual ~Test() = default;
  virtual void SetUp() {}
  virtual void TearDown() {}
  virtual void Body() = 0;
};

// 断言失败时抛出的控制流异常（ASSERT_* / FAIL 用）
struct Abort {};

/**
 * 收集失败信息，析构时上报。
 *
 * `active == false` 时是"沉默对象"：正常通过断言也会构造一个，
 * 但只有失败的那个才会上报——这样断言可以写成表达式，从而支持
 * `EXPECT_EQ(a, b) << "附加信息"` 的流式写法。
 */
class Failure {
 public:
  Failure(const char* file, int line, bool fatal, bool active = true);
  Failure(Failure&& other) noexcept;
  ~Failure() noexcept(false);

  Failure(const Failure&) = delete;
  Failure& operator=(const Failure&) = delete;
  Failure& operator=(Failure&&) = delete;

  template <class T>
  Failure& operator<<(const T& value) {
    if (active) {
      stream << value;
    }
    return *this;
  }

 private:
  std::ostringstream stream;
  const char* file;
  int line;
  bool fatal;
  bool active;
};

// 注册：TEST 用简单函数，TEST_F 用工厂
using Factory = Test* (*)();
void Register(const char* suite, const char* name, void (*body)());
void RegisterFixture(const char* suite, const char* name, Factory factory);

// 运行全部用例，返回失败数
int RunAll();

// 捕获标准输出（给"执行代码并比对输出"这类用例）
void CaptureStdout();
std::string GetCapturedStdout();

// 简易的值格式化，用于失败信息
template <class T>
std::string Describe(const T& value) {
  if constexpr (requires { value.ToStdString(); }) {
    return value.ToStdString();
  } else if constexpr (std::is_same_v<T, std::string>) {
    return value;
  } else if constexpr (std::is_enum_v<T>) {
    return std::to_string(static_cast<long long>(value));
  } else if constexpr (requires(std::ostream& out, const T& item) {
    out << item;
  }) {
    std::ostringstream stream;
    stream << value;
    return stream.str();
  } else {
    return "<不可打印>";
  }
}

template <class A, class B>
Failure Compare(
  const A& lhs,
  const B& rhs,
  bool equal,
  const char* text,
  const char* file,
  int line,
  bool fatal
) {
  const bool ok = equal;
  Failure failure(file, line, fatal, !ok);
  if (!ok) {
    failure << text << " 左: " << Describe(lhs) << " 右: " << Describe(rhs);
  }
  return failure;
}

}  // namespace ts::test

// -------------------------------
// 宏
// -------------------------------

#define TS_CONCAT_INNER(a, b) a##b
#define TS_CONCAT(a, b) TS_CONCAT_INNER(a, b)

#define TEST(suite, name)                                                 \
  static void suite##_##name##_Body();                                    \
  static const int suite##_##name##_Registrar =                           \
    (::ts::test::Register(#suite, #name, &suite##_##name##_Body), 0);     \
  static void suite##_##name##_Body()

#define TEST_F(fixture, name)                                             \
  struct fixture##_##name##_Case : fixture {                              \
    void Body() override;                                                 \
  };                                                                      \
  static ::ts::test::Test* fixture##_##name##_Factory() {                 \
    return new fixture##_##name##_Case();                                 \
  }                                                                       \
  static const int fixture##_##name##_Registrar = (                       \
    ::ts::test::RegisterFixture(#fixture, #name, &fixture##_##name##_Factory), \
    0                                                                     \
  );                                                                      \
  void fixture##_##name##_Case::Body()

#define TS_FAIL_AT(fatal) ::ts::test::Failure(__FILE__, __LINE__, fatal)
#define FAIL() TS_FAIL_AT(true)

#define EXPECT_TRUE(value) \
  ::ts::test::Compare((value), true, static_cast<bool>(value), "期望为真;", __FILE__, __LINE__, false)
#define EXPECT_FALSE(value) \
  ::ts::test::Compare((value), false, !static_cast<bool>(value), "期望为假;", __FILE__, __LINE__, false)
#define ASSERT_TRUE(value) \
  ::ts::test::Compare((value), true, static_cast<bool>(value), "期望为真;", __FILE__, __LINE__, true)
#define ASSERT_FALSE(value) \
  ::ts::test::Compare((value), false, !static_cast<bool>(value), "期望为假;", __FILE__, __LINE__, true)

#define EXPECT_EQ(a, b) \
  ::ts::test::Compare((a), (b), (a) == (b), "期望相等;", __FILE__, __LINE__, false)
#define EXPECT_NE(a, b) \
  ::ts::test::Compare((a), (b), (a) != (b), "期望不等;", __FILE__, __LINE__, false)
#define EXPECT_LT(a, b) \
  ::ts::test::Compare((a), (b), (a) < (b), "期望小于;", __FILE__, __LINE__, false)
#define EXPECT_GT(a, b) \
  ::ts::test::Compare((a), (b), (a) > (b), "期望大于;", __FILE__, __LINE__, false)
#define EXPECT_LE(a, b) \
  ::ts::test::Compare((a), (b), (a) <= (b), "期望小于等于;", __FILE__, __LINE__, false)
#define EXPECT_GE(a, b) \
  ::ts::test::Compare((a), (b), (a) >= (b), "期望大于等于;", __FILE__, __LINE__, false)
#define ASSERT_EQ(a, b) \
  ::ts::test::Compare((a), (b), (a) == (b), "期望相等;", __FILE__, __LINE__, true)
#define ASSERT_NE(a, b) \
  ::ts::test::Compare((a), (b), (a) != (b), "期望不等;", __FILE__, __LINE__, true)
#define ASSERT_GE(a, b) \
  ::ts::test::Compare((a), (b), (a) >= (b), "期望大于等于;", __FILE__, __LINE__, true)

#define EXPECT_STREQ(a, b) \
  ::ts::test::Compare( \
    std::string(a), std::string(b), std::string(a) == std::string(b), \
    "期望字符串相等;", __FILE__, __LINE__, false \
  )

#define EXPECT_DOUBLE_EQ(a, b) \
  ::ts::test::Compare( \
    (a), (b), \
    std::fabs((a) - (b)) <= 1e-9 * std::fmax(1.0, std::fabs(static_cast<double>(b))), \
    "期望浮点相等;", __FILE__, __LINE__, false \
  )

#define TS_EXPECT_THROW(statement, exception, fatal)                      \
  do {                                                                    \
    bool ts_caught = false;                                               \
    try {                                                                 \
      statement;                                                          \
    } catch (const exception&) {                                          \
      ts_caught = true;                                                   \
    } catch (...) {                                                       \
      TS_FAIL_AT(fatal) << "抛出了非预期类型的异常; 期望: " #exception;    \
    }                                                                     \
    if (!ts_caught) {                                                     \
      TS_FAIL_AT(fatal) << "期望抛出 " #exception "，但没有抛出";          \
    }                                                                     \
  } while (false)

#define EXPECT_THROW(statement, exception) TS_EXPECT_THROW(statement, exception, false)
#define ASSERT_THROW(statement, exception) TS_EXPECT_THROW(statement, exception, true)

#endif  // TENSORSLOW_TESTFRAMEWORK_H
