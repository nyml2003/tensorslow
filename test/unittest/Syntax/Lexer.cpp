#include <cstdint>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "../TestFramework.h"

#include "Syntax/Lexer.h"
#include "Syntax/Token.h"

using namespace tensorslow::Syntax;  // NOLINT

namespace {

// 词法结果只存字节区间，所以源码必须跟结果一起持有
struct Lexed {
  std::string source;
  NameTable names;
  LexResult result;
};

Lexed Lex(std::string source) {
  NameTable names;
  LexResult result;
  {
    Lexer lexer(source, names);
    result = lexer.Tokenize();
  }
  return Lexed{std::move(source), std::move(names), std::move(result)};
}

std::vector<TokenKind> Kinds(const Lexed& lexed) {
  std::vector<TokenKind> kinds;
  for (const auto& token : lexed.result.tokens) {
    kinds.push_back(token.kind);
  }
  return kinds;
}

std::string Text(const Lexed& lexed, std::size_t index) {
  return std::string(Lexeme(lexed.result.tokens[index], lexed.source));
}

std::int64_t IntValue(const Lexed& lexed, std::size_t index) {
  return lexed.result.integers[lexed.result.tokens[index].valueIndex];
}

double FloatValue(const Lexed& lexed, std::size_t index) {
  return lexed.result.floats[lexed.result.tokens[index].valueIndex];
}

std::string StringValue(const Lexed& lexed, std::size_t index) {
  return lexed.result.strings[lexed.result.tokens[index].valueIndex]
    .ToStdString();
}

}  // namespace

TEST(LexerTest, DeclWithSemicolon) {
  const auto lexed = Lex("let x = 1;");
  const auto& tokens = lexed.result.tokens;
  ASSERT_EQ(tokens.size(), 6U);
  EXPECT_EQ(tokens[0].kind, TokenKind::KwLet);
  EXPECT_EQ(tokens[1].kind, TokenKind::Identifier);
  EXPECT_EQ(Text(lexed, 1), "x");
  EXPECT_EQ(tokens[2].kind, TokenKind::Assign);
  EXPECT_EQ(tokens[3].kind, TokenKind::IntLiteral);
  EXPECT_EQ(IntValue(lexed, 3), 1);
  EXPECT_EQ(tokens[4].kind, TokenKind::Semicolon);
  EXPECT_EQ(tokens[5].kind, TokenKind::EndOfFile);
}

TEST(LexerTest, TokenIsCompactAndZeroCopy) {
  // 记号只存偏移，不持有字符串
  EXPECT_EQ(sizeof(Token), 24U);
  EXPECT_TRUE(std::is_trivially_copyable_v<Token>);

  const auto lexed = Lex("identifier");
  EXPECT_EQ(Text(lexed, 0), "identifier");
  // 切片指向源码本身
  const auto view = Lexeme(lexed.result.tokens[0], lexed.source);
  EXPECT_GE(view.data(), lexed.source.data());
  EXPECT_LT(view.data(), lexed.source.data() + lexed.source.size());
}

TEST(LexerTest, Numbers) {
  EXPECT_EQ(IntValue(Lex("42"), 0), 42);
  EXPECT_EQ(Lex("3.14").result.tokens[0].kind, TokenKind::FloatLiteral);
  EXPECT_DOUBLE_EQ(FloatValue(Lex("3.14"), 0), 3.14);
  EXPECT_DOUBLE_EQ(FloatValue(Lex("1e3"), 0), 1000.0);
  EXPECT_DOUBLE_EQ(FloatValue(Lex("2.5e-3"), 0), 0.0025);
  EXPECT_EQ(IntValue(Lex("0xFF"), 0), 255);
  EXPECT_EQ(IntValue(Lex("0x1f"), 0), 31);
}

TEST(LexerTest, StringsAndEscapes) {
  const auto plain = Lex("'hello'");
  EXPECT_EQ(plain.result.tokens[0].kind, TokenKind::StringLiteral);
  EXPECT_EQ(StringValue(plain, 0), "hello");

  // 源码是 "a\n\t"，转义后应得到真正的换行与制表符
  const auto escaped = Lex("\"a\\n\\t\"");
  EXPECT_EQ(StringValue(escaped, 0), "a\n\t");

  const auto quotes = Lex("\"he said \\\"hi\\\"\"");
  EXPECT_EQ(StringValue(quotes, 0), "he said \"hi\"");

  const auto hex = Lex("'\\x41'");
  EXPECT_EQ(StringValue(hex, 0), "A");
}

TEST(LexerTest, UnicodeEscapes) {
  // \uXXXX 直接编码成 UTF-8
  EXPECT_EQ(StringValue(Lex("'\\u4e2d\\u6587'"), 0), "中文");
  // 代理对合并成一个码点（🎉 = U+1F389）
  EXPECT_EQ(StringValue(Lex("'\\ud83c\\udf89'"), 0), "🎉");
  // 源码里直接写的 UTF-8 也原样保留
  EXPECT_EQ(StringValue(Lex("'中文🎉'"), 0), "中文🎉");
  // 非法转义
  EXPECT_THROW(Lex("'\\u12'"), std::runtime_error);
  EXPECT_THROW(Lex("'\\udc00'"), std::runtime_error);
}

TEST(LexerTest, KeywordsVersusIdentifiers) {
  EXPECT_EQ(Lex("let").result.tokens[0].kind, TokenKind::KwLet);
  EXPECT_EQ(Lex("letter").result.tokens[0].kind, TokenKind::Identifier);
  EXPECT_EQ(Lex("$foo_1").result.tokens[0].kind, TokenKind::Identifier);
  EXPECT_EQ(Lex("this").result.tokens[0].kind, TokenKind::KwThis);
  EXPECT_EQ(Lex("extends").result.tokens[0].kind, TokenKind::KwExtends);
}

TEST(LexerTest, LongestMatchOperators) {
  EXPECT_EQ(Lex("===").result.tokens[0].kind, TokenKind::StrictEq);
  EXPECT_EQ(Lex("==").result.tokens[0].kind, TokenKind::EqEq);
  EXPECT_EQ(Lex("=").result.tokens[0].kind, TokenKind::Assign);
  EXPECT_EQ(Lex("!==").result.tokens[0].kind, TokenKind::StrictNotEq);
  EXPECT_EQ(Lex(">>>").result.tokens[0].kind, TokenKind::UShr);
  EXPECT_EQ(Lex(">>").result.tokens[0].kind, TokenKind::Shr);
  EXPECT_EQ(Lex("=>").result.tokens[0].kind, TokenKind::Arrow);
  EXPECT_EQ(Lex("?.").result.tokens[0].kind, TokenKind::QuestionDot);
  EXPECT_EQ(Lex("**").result.tokens[0].kind, TokenKind::StarStar);
  EXPECT_EQ(Lex("++").result.tokens[0].kind, TokenKind::PlusPlus);
  EXPECT_EQ(Lex("+=").result.tokens[0].kind, TokenKind::PlusAssign);
}

TEST(LexerTest, CommentsAreSkipped) {
  EXPECT_EQ(
    Kinds(Lex("// 行注释\nlet x;")),
    (std::vector<TokenKind>{
      TokenKind::KwLet, TokenKind::Identifier, TokenKind::Semicolon,
      TokenKind::EndOfFile})
  );
  EXPECT_EQ(
    Kinds(Lex("/* 块\n注释 */ x")),
    (std::vector<TokenKind>{TokenKind::Identifier, TokenKind::EndOfFile})
  );
}

TEST(LexerTest, TracksLineAndColumn) {
  const auto lexed = Lex("let x;\nlet y;");
  const auto& tokens = lexed.result.tokens;
  ASSERT_EQ(tokens.size(), 7U);
  EXPECT_EQ(tokens[0].line, 1U);
  EXPECT_EQ(tokens[0].column, 1U);
  EXPECT_EQ(tokens[2].column, 6U);
  EXPECT_EQ(tokens[3].line, 2U);
  EXPECT_EQ(tokens[3].column, 1U);
  EXPECT_EQ(tokens[4].line, 2U);
  EXPECT_EQ(tokens[4].column, 5U);
}

TEST(LexerTest, BracesAndSemicolonsForLlOne) {
  EXPECT_EQ(
    Kinds(Lex("if (a) { b; }")),
    (std::vector<TokenKind>{
      TokenKind::KwIf, TokenKind::LParen, TokenKind::Identifier,
      TokenKind::RParen, TokenKind::LBrace, TokenKind::Identifier,
      TokenKind::Semicolon, TokenKind::RBrace, TokenKind::EndOfFile})
  );
}

TEST(LexerTest, ReportsErrorsWithPosition) {
  EXPECT_THROW(Lex("'unterminated"), std::runtime_error);
  EXPECT_THROW(Lex("/* unclosed"), std::runtime_error);
  EXPECT_THROW(Lex("let x = 1 # 2;"), std::runtime_error);
  EXPECT_THROW(Lex("\"bad \\q\""), std::runtime_error);

  try {
    Lex("let x = #;");
    FAIL() << "应当抛出异常";
  } catch (const std::runtime_error& error) {
    const std::string message = error.what();
    EXPECT_NE(message.find("1:9"), std::string::npos) << message;
  }
}
