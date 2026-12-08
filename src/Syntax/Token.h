#ifndef TENSORSLOW_SYNTAX_TOKEN_H
#define TENSORSLOW_SYNTAX_TOKEN_H

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "Collections/Utf8String.h"

namespace tensorslow::Syntax {

// 类 JS 语法的记号种类。
// 约定：不做自动分号插入（ASI），语句一律以 ';' 结尾，换行不产生记号。
enum class TokenKind : std::uint8_t {
  EndOfFile,

  IntLiteral,
  FloatLiteral,
  StringLiteral,
  Identifier,

  // 关键字
  KwLet,
  KwConst,
  KwVar,
  KwFunction,
  KwReturn,
  KwYield,
  KwIf,
  KwElse,
  KwWhile,
  KwFor,
  KwBreak,
  KwContinue,
  KwClass,
  KwExtends,
  KwNew,
  KwThis,
  KwTrue,
  KwFalse,
  KwNull,
  KwIn,
  KwOf,

  // 分隔符
  LParen,
  RParen,
  LBrace,
  RBrace,
  LBracket,
  RBracket,
  Comma,
  Semicolon,
  Colon,
  Dot,
  Arrow,       // =>
  Question,    // ?
  QuestionDot, // ?.

  // 运算符
  Assign,
  Plus,
  Minus,
  Star,
  Slash,
  Percent,
  StarStar,
  EqEq,
  NotEq,
  StrictEq,
  StrictNotEq,
  Lt,
  Le,
  Gt,
  Ge,
  AndAnd,
  OrOr,
  Not,
  Amp,
  Pipe,
  Caret,
  Tilde,
  Shl,
  Shr,
  UShr,
  PlusAssign,
  MinusAssign,
  StarAssign,
  SlashAssign,
  PercentAssign,
  PlusPlus,
  MinusMinus,
  At,          // @ 矩阵乘法
};

/**
 * 记号，24 字节，**不持有任何字符**。
 *
 * 原来的版本每个记号都存一份 `std::string lexeme`（120 字节 + 一次分配），
 * 实测词法阶段 0.57ms/轮基本都耗在这里。现在只存源码里的字节区间，
 * 需要文本时用 `Lexeme(token, source)` 现场切——零拷贝。
 */
struct Token {
  TokenKind kind = TokenKind::EndOfFile;
  std::uint32_t begin = 0;  // 源码字节偏移（闭）
  std::uint32_t end = 0;    // 源码字节偏移（开）
  std::uint32_t line = 1;
  std::uint32_t column = 1;
  // 字面量值在 LexResult 侧表里的下标（按 kind 决定查哪张表）
  std::uint32_t valueIndex = 0;
};

// 取记号对应的源码文本（零拷贝）
[[nodiscard]] std::string_view Lexeme(
  const Token& token,
  std::string_view source
);

/**
 * 词法结果：记号流 + 字面量值的侧表。
 * 值不塞进 Token，是为了让记号流保持 24 字节、遍历时缓存友好。
 */
struct LexResult {
  std::vector<Token> tokens;
  std::vector<std::int64_t> integers;
  std::vector<double> floats;
  std::vector<Collections::Utf8String> strings;
};

// 把记号种类转成可读名字，用于错误信息与测试
[[nodiscard]] const char* ToString(TokenKind kind);

}  // namespace tensorslow::Syntax

#endif  // TENSORSLOW_SYNTAX_TOKEN_H
