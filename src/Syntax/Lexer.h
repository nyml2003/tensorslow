#ifndef TENSORSLOW_SYNTAX_LEXER_H
#define TENSORSLOW_SYNTAX_LEXER_H

#include <cstddef>
#include <string>
#include <string_view>

#include "Collections/Utf8StringBuilder.h"
#include "Syntax/Symbol.h"
#include "Syntax/Token.h"

namespace tensorslow::Syntax {

/**
 * 手写词法器：替代 ANTLR 生成的 Python3Lexer。
 *
 * 借用式：只持有 `std::string_view`，源码必须比词法结果活得久。
 * 产物里只存字节区间，所以即使源码的 std::string 被移动也仍然有效。
 */
class Lexer {
 public:
  Lexer(std::string_view source, NameTable& names)
    : sourceText(source), nameTable(names) {}

  // 一次性切分全部记号，末尾一定有一个 EndOfFile
  // 出错时抛 std::runtime_error，消息形如 "2:7: 未闭合的字符串"
  [[nodiscard]] LexResult Tokenize();

 private:
  [[nodiscard]] bool AtEnd() const { return cursor >= sourceText.size(); }
  [[nodiscard]] char Peek(std::size_t offset = 0) const {
    const auto pos = cursor + offset;
    return pos < sourceText.size() ? sourceText[pos] : '\0';
  }
  char Advance();
  bool Match(char expected);
  void SkipWhitespaceAndComments();

  Token Make(
    TokenKind kind,
    std::size_t start,
    std::size_t startLine,
    std::size_t startColumn
  ) const;
  [[noreturn]] void Error(const std::string& message) const;
  [[noreturn]] void ErrorAt(
    std::size_t atLine,
    std::size_t atColumn,
    const std::string& message
  ) const;

  void ScanIdentifierOrKeyword(
    std::size_t start,
    std::size_t startLine,
    std::size_t startColumn,
    LexResult& out
  );
  void ScanNumber(
    std::size_t start,
    std::size_t startLine,
    std::size_t startColumn,
    LexResult& out
  );
  [[nodiscard]] std::uint32_t ReadHex4();

  void ScanString(
    std::size_t start,
    std::size_t startLine,
    std::size_t startColumn,
    LexResult& out
  );

  std::string_view sourceText;
  NameTable& nameTable;
  std::size_t cursor = 0;
  std::size_t line = 1;
  std::size_t column = 1;
};

}  // namespace tensorslow::Syntax

#endif  // TENSORSLOW_SYNTAX_LEXER_H
