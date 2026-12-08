#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../TestFramework.h"

#include "Syntax/Ast.h"
#include "Syntax/Lexer.h"
#include "Syntax/Parser.h"

using namespace tensorslow::Syntax;  // NOLINT

namespace {

// 词法 + 语法一条龙，返回 S-表达式
std::string ParseDump(const std::string& source) {
  NameTable names;
  LexResult result;
  {
    Lexer lexer(source, names);
    result = lexer.Tokenize();
  }
  AstArena arena;
  Parser parser(std::move(result), source, names, arena);
  const AstId root = parser.ParseProgram();
  return Dump(arena, root, names);
}

}  // namespace

TEST(ParserTest, OperatorPrecedence) {
  EXPECT_EQ(ParseDump("1 + 2 * 3;"), "(program (expr (+ 1 (* 2 3))))");
  EXPECT_EQ(ParseDump("1 * 2 + 3;"), "(program (expr (+ (* 1 2) 3)))");
  EXPECT_EQ(ParseDump("(1 + 2) * 3;"), "(program (expr (* (+ 1 2) 3)))");
  EXPECT_EQ(ParseDump("a || b && c;"), "(program (expr (|| a (&& b c))))");
  EXPECT_EQ(
    ParseDump("a | b ^ c & d;"), "(program (expr (| a (^ b (& c d)))))"
  );
}

TEST(ParserTest, AssociativityAndUntypedOps) {
  // 减法左结合
  EXPECT_EQ(ParseDump("1 - 2 - 3;"), "(program (expr (- (- 1 2) 3)))");
  // 赋值右结合
  EXPECT_EQ(ParseDump("a = b = 1;"), "(program (expr (= a (= b 1))))");
  // 复合赋值
  EXPECT_EQ(ParseDump("a += 1;"), "(program (expr (+= a 1)))");
  // 三元右结合
  EXPECT_EQ(
    ParseDump("a ? b : c ? d : e;"),
    "(program (expr (?: a b (?: c d e))))"
  );
  // 一元前缀可叠加
  EXPECT_EQ(ParseDump("!-x;"), "(program (expr (! (- x))))");
}

TEST(ParserTest, PostfixChain) {
  EXPECT_EQ(
    ParseDump("a.b(1)[2];"), "(program (expr ([] (call (. #b a) 1) 2)))"
  );
  EXPECT_EQ(
    ParseDump("a?.b;"), "(program (expr (?. #b a)))"
  );
  EXPECT_EQ(
    ParseDump("new Point(1, 2);"),
    "(program (expr (new Point 1 2)))"
  );
}

TEST(ParserTest, LiteralsAndCollections) {
  EXPECT_EQ(ParseDump("true; false; null; this;"),
            "(program (expr true) (expr false) (expr null) (expr this))");
  EXPECT_EQ(ParseDump("[1, 2, 3];"), "(program (expr (array 1 2 3)))");
  EXPECT_EQ(ParseDump("[];"), "(program (expr (array)))");
  // 对象字面量作为表达式语句必须加括号
  EXPECT_EQ(
    ParseDump("({a: 1, \"b\": 2});"),
    "(program (expr (obj (a 1) (b 2))))"
  );
  EXPECT_EQ(ParseDump("\"hi\";"), "(program (expr \"hi\"))");
}

TEST(ParserTest, Declarations) {
  EXPECT_EQ(ParseDump("let x = 1;"), "(program (var x 1))");
  EXPECT_EQ(ParseDump("const y;"), "(program (var y))");
  EXPECT_EQ(
    ParseDump("function f(a, b) { return a; }"),
    "(program (func f (params a b) (block (return a))))"
  );
  EXPECT_EQ(
    ParseDump("class A extends B { f() { } }"),
    "(program (class A extends B (method f (params) (block))))"
  );
}

TEST(ParserTest, ControlFlow) {
  EXPECT_EQ(
    ParseDump("if (a) { b; } else { c; }"),
    "(program (if a (block (expr b)) (block (expr c))))"
  );
  EXPECT_EQ(
    ParseDump("while (a) { b; }"), "(program (while a (block (expr b))))"
  );
  EXPECT_EQ(
    ParseDump("for (let i = 0; i < 3; i = i + 1) { x; }"),
    "(program (for (var i 0) (< i 3) (= i (+ i 1)) (block (expr x))))"
  );
  EXPECT_EQ(
    ParseDump("for (;;) { break; }"),
    "(program (for _ _ _ (block (break))))"
  );
  EXPECT_EQ(
    ParseDump("for (const x of items) { p(x); }"),
    "(program (for-of x items (block (expr (call p x)))))"
  );
  EXPECT_EQ(
    ParseDump("for (const k in obj) { continue; }"),
    "(program (for-in k obj (block (continue))))"
  );
}

TEST(ParserTest, FunctionExpression) {
  EXPECT_EQ(
    ParseDump("let f = function (x) { return x; };"),
    "(program (var f (fn (params x) (block (return x)))))"
  );
}

TEST(ParserTest, ReportsMissingSemicolon) {
  try {
    ParseDump("let x = 1");
    FAIL() << "缺少分号应当报错";
  } catch (const std::runtime_error& error) {
    const std::string message = error.what();
    EXPECT_NE(message.find("期望 ';'"), std::string::npos) << message;
  }
}

TEST(ParserTest, StatementStartingWithBraceIsBlock) {
  // LL(1) 规则：语句开头的 { 是块语句，不是对象字面量，
  // 所以这里的 `a: 1` 会被当成不支持的标签语句而报错。
  EXPECT_THROW(ParseDump("{a: 1};"), std::runtime_error);
}

TEST(ParserTest, ReportsUnexpectedToken) {
  EXPECT_THROW(ParseDump("let = 1;"), std::runtime_error);
  EXPECT_THROW(ParseDump("function () { }"), std::runtime_error);
  EXPECT_THROW(ParseDump("1 + ;"), std::runtime_error);
}
