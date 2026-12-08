#include <stdexcept>
#include <string>

#include "../test_default.h"

#include "IR/IRHelper.h"
#include "Lowering/Lowering.h"
#include "Object/Core/CoreHelper.h"
#include "Runtime/VirtualMachine.h"

using namespace tensorslow;  // NOLINT

namespace {

// 编译并执行一段类 JS 源码，返回它打印出来的内容
std::string RunJavaScript(const std::string& source) {
  auto code = Lowering::CompileJavaScript(source, "testModule");
  testing::internal::CaptureStdout();
  Runtime::VirtualMachine::Run(code);
  return testing::internal::GetCapturedStdout();
}

}  // namespace

class LoweringTest : public ::testing::Test {
 protected:
  void SetUp() override {
    Object::LoadBootstrapClasses();
    Object::LoadRuntimeSupportClasses();
    IR::RegisterIRClasses();
  }
};

TEST_F(LoweringTest, ArithmeticAndPrint) {
  EXPECT_EQ(RunJavaScript("print(1 + 2 * 3);"), "7\n");
}

TEST_F(LoweringTest, VariablesAndAssignment) {
  EXPECT_EQ(
    RunJavaScript("let x = 10; x = x + 5; print(x);"), "15\n"
  );
}

TEST_F(LoweringTest, IfElse) {
  EXPECT_EQ(
    RunJavaScript("let x = 3; if (x > 2) { print(1); } else { print(0); }"),
    "1\n"
  );
  EXPECT_EQ(
    RunJavaScript("let x = 1; if (x > 2) { print(1); } else { print(0); }"),
    "0\n"
  );
}

TEST_F(LoweringTest, WhileLoop) {
  EXPECT_EQ(
    RunJavaScript(
      "let i = 0; let total = 0;"
      "while (i < 5) { total = total + i; i = i + 1; }"
      "print(total);"
    ),
    "10\n"
  );
}

TEST_F(LoweringTest, FunctionCallAndRecursion) {
  EXPECT_EQ(
    RunJavaScript(
      "function fib(n) {"
      "  if (n < 2) { return n; }"
      "  return fib(n - 1) + fib(n - 2);"
      "}"
      "print(fib(10));"
    ),
    "55\n"
  );
}

TEST_F(LoweringTest, ClassicForDesugarsToWhile) {
  EXPECT_EQ(
    RunJavaScript(
      "let total = 0;"
      "for (let i = 0; i < 5; i = i + 1) { total = total + i; }"
      "print(total);"
    ),
    "10\n"
  );
}

TEST_F(LoweringTest, ForOfIteratesList) {
  EXPECT_EQ(
    RunJavaScript(
      "let items = [1, 2, 3];"
      "let sum = 0;"
      "for (const x of items) { sum = sum + x; }"
      "print(sum);"
    ),
    "6\n"
  );
}

TEST_F(LoweringTest, ClassWithMethod) {
  EXPECT_EQ(
    RunJavaScript(
      "class Animal {"
      "  speak(self) { print(42); }"
      "}"
      "let a = Animal();"
      "a.speak();"
    ),
    "42\n"
  );
}

TEST_F(LoweringTest, ClassInheritance) {
  EXPECT_EQ(
    RunJavaScript(
      "class Base {"
      "  name(self) { return 1; }"
      "}"
      "class Derived extends Base {"
      "  name(self) { return 2; }"
      "}"
      "let d = Derived();"
      "print(d.name());"
    ),
    "2\n"
  );
}

TEST_F(LoweringTest, UnsupportedConstructReportsPosition) {
  try {
    RunJavaScript("while (1) { break; }");
    FAIL() << "break 目前应当报错";
  } catch (const std::runtime_error& error) {
    const std::string message = error.what();
    EXPECT_NE(message.find("降级暂不支持"), std::string::npos) << message;
    EXPECT_NE(message.find("1:"), std::string::npos) << message;
  }
}
