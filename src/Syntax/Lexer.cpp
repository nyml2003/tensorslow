#include "Syntax/Lexer.h"

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace tensorslow::Syntax {

std::string_view Lexeme(const Token& token, std::string_view source) {
  if (token.begin >= source.size()) {
    return {};
  }
  const auto end = token.end <= source.size() ? token.end : source.size();
  return source.substr(token.begin, end - token.begin);
}

namespace {

bool IsDigit(char c) { return c >= '0' && c <= '9'; }

bool IsHexDigit(char c) {
  return IsDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool IsIdentifierStart(char c) {
  return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_' ||
         c == '$';
}

bool IsIdentifierPart(char c) { return IsIdentifierStart(c) || IsDigit(c); }

int HexValue(char c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c >= 'a' && c <= 'f') {
    return c - 'a' + 10;
  }
  return c - 'A' + 10;
}

// 关键字表：键指向字符串字面量（静态存储），可直接用 string_view 做键
const std::unordered_map<std::string_view, TokenKind>& Keywords() {
  static const std::unordered_map<std::string_view, TokenKind> keywordTable = {
    {"let", TokenKind::KwLet},
    {"const", TokenKind::KwConst},
    {"var", TokenKind::KwVar},
    {"function", TokenKind::KwFunction},
    {"return", TokenKind::KwReturn},
    {"yield", TokenKind::KwYield},
    {"if", TokenKind::KwIf},
    {"else", TokenKind::KwElse},
    {"while", TokenKind::KwWhile},
    {"for", TokenKind::KwFor},
    {"break", TokenKind::KwBreak},
    {"continue", TokenKind::KwContinue},
    {"class", TokenKind::KwClass},
    {"extends", TokenKind::KwExtends},
    {"new", TokenKind::KwNew},
    {"this", TokenKind::KwThis},
    {"true", TokenKind::KwTrue},
    {"false", TokenKind::KwFalse},
    {"null", TokenKind::KwNull},
    {"in", TokenKind::KwIn},
    {"of", TokenKind::KwOf},
  };
  return keywordTable;
}

}  // namespace

char Lexer::Advance() {
  const char c = sourceText[cursor];
  cursor += 1;
  if (c == '\n') {
    line += 1;
    column = 1;
  } else {
    column += 1;
  }
  return c;
}

bool Lexer::Match(char expected) {
  if (Peek() != expected) {
    return false;
  }
  Advance();
  return true;
}

void Lexer::Error(const std::string& message) const {
  ErrorAt(line, column, message);
}

void Lexer::ErrorAt(
  std::size_t atLine,
  std::size_t atColumn,
  const std::string& message
) const {
  throw std::runtime_error(
    std::to_string(atLine) + ":" + std::to_string(atColumn) + ": " + message
  );
}

Token Lexer::Make(
  TokenKind kind,
  std::size_t start,
  std::size_t startLine,
  std::size_t startColumn
) const {
  Token token;
  token.kind = kind;
  token.begin = static_cast<std::uint32_t>(start);
  token.end = static_cast<std::uint32_t>(cursor);
  token.line = static_cast<std::uint32_t>(startLine);
  token.column = static_cast<std::uint32_t>(startColumn);
  return token;
}

void Lexer::SkipWhitespaceAndComments() {
  while (!AtEnd()) {
    const char c = Peek();
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
      Advance();
      continue;
    }
    if (c == '/' && Peek(1) == '/') {
      while (!AtEnd() && Peek() != '\n') {
        Advance();
      }
      continue;
    }
    if (c == '/' && Peek(1) == '*') {
      Advance();
      Advance();
      bool closed = false;
      while (!AtEnd()) {
        if (Peek() == '*' && Peek(1) == '/') {
          Advance();
          Advance();
          closed = true;
          break;
        }
        Advance();
      }
      if (!closed) {
        Error("未闭合的块注释");
      }
      continue;
    }
    break;
  }
}

void Lexer::ScanIdentifierOrKeyword(
  std::size_t start,
  std::size_t startLine,
  std::size_t startColumn,
  LexResult& out
) {
  while (IsIdentifierPart(Peek())) {
    Advance();
  }
  Token token = Make(TokenKind::Identifier, start, startLine, startColumn);
  const auto text = Lexeme(token, sourceText);
  const auto& keywords = Keywords();
  if (const auto iter = keywords.find(text); iter != keywords.end()) {
    token.kind = iter->second;
  } else {
    // 标识符在这里就登记成符号，parser 阶段不用再做任何哈希
    token.valueIndex = nameTable.Intern(text);
  }
  out.tokens.push_back(token);
}

void Lexer::ScanNumber(
  std::size_t start,
  std::size_t startLine,
  std::size_t startColumn,
  LexResult& out
) {
  constexpr auto maxInt =
    static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());

  // 十六进制整数
  if (Peek() == '0' && (Peek(1) == 'x' || Peek(1) == 'X')) {
    Advance();
    Advance();
    if (!IsHexDigit(Peek())) {
      Error("0x 后面缺少十六进制数字");
    }
    std::uint64_t magnitude = 0;
    while (IsHexDigit(Peek())) {
      const auto digit = static_cast<std::uint64_t>(HexValue(Advance()));
      if (magnitude > (maxInt - digit) / 16U) {
        ErrorAt(startLine, startColumn, "整数字面量超出范围");
      }
      magnitude = magnitude * 16U + digit;
    }
    Token token = Make(TokenKind::IntLiteral, start, startLine, startColumn);
    token.valueIndex = static_cast<std::uint32_t>(out.integers.size());
    out.integers.push_back(static_cast<std::int64_t>(magnitude));
    out.tokens.push_back(token);
    return;
  }

  bool isFloat = false;
  std::uint64_t magnitude = 0;
  bool overflow = false;
  while (IsDigit(Peek())) {
    const auto digit = static_cast<std::uint64_t>(Advance() - '0');
    if (magnitude > (maxInt - digit) / 10U) {
      overflow = true;
    }
    magnitude = magnitude * 10U + digit;
  }
  if (Peek() == '.' && IsDigit(Peek(1))) {
    isFloat = true;
    Advance();
    while (IsDigit(Peek())) {
      Advance();
    }
  }
  if (Peek() == 'e' || Peek() == 'E') {
    const char next = Peek(1);
    const bool signedExponent = (next == '+' || next == '-') && IsDigit(Peek(2));
    if (IsDigit(next) || signedExponent) {
      isFloat = true;
      Advance();
      if (Peek() == '+' || Peek() == '-') {
        Advance();
      }
      while (IsDigit(Peek())) {
        Advance();
      }
    }
  }

  if (isFloat) {
    // 浮点很少见，允许一次拷贝交给 strtod
    const std::string text(sourceText.substr(start, cursor - start));
    Token token = Make(TokenKind::FloatLiteral, start, startLine, startColumn);
    token.valueIndex = static_cast<std::uint32_t>(out.floats.size());
    out.floats.push_back(std::strtod(text.c_str(), nullptr));
    out.tokens.push_back(token);
    return;
  }

  if (overflow) {
    ErrorAt(startLine, startColumn, "整数字面量超出范围");
  }
  Token token = Make(TokenKind::IntLiteral, start, startLine, startColumn);
  token.valueIndex = static_cast<std::uint32_t>(out.integers.size());
  out.integers.push_back(static_cast<std::int64_t>(magnitude));
  out.tokens.push_back(token);
}

std::uint32_t Lexer::ReadHex4() {
  std::uint32_t value = 0;
  for (int i = 0; i < 4; ++i) {
    if (!IsHexDigit(Peek())) {
      Error("\\u 后面需要四个十六进制数字");
    }
    value = (value << 4U) | static_cast<std::uint32_t>(HexValue(Advance()));
  }
  return value;
}

void Lexer::ScanString(
  std::size_t start,
  std::size_t startLine,
  std::size_t startColumn,
  LexResult& out
) {
  const char quote = Advance();
  // 直接解码进 Utf8String 的构建器：不再经过 std::string
  Collections::Utf8StringBuilder builder;
  while (true) {
    if (AtEnd()) {
      ErrorAt(startLine, startColumn, "未闭合的字符串");
    }
    const char c = Advance();
    if (c == quote) {
      break;
    }
    if (c == '\n') {
      ErrorAt(startLine, startColumn, "字符串中不允许直接换行");
    }
    if (c != '\\') {
      builder.AppendByte(c);
      continue;
    }
    if (AtEnd()) {
      ErrorAt(startLine, startColumn, "未闭合的字符串");
    }
    const char escaped = Advance();
    switch (escaped) {
      case 'n':
        builder.AppendByte('\n');
        break;
      case 't':
        builder.AppendByte('\t');
        break;
      case 'r':
        builder.AppendByte('\r');
        break;
      case '0':
        builder.AppendByte('\0');
        break;
      case '\\':
        builder.AppendByte('\\');
        break;
      case '\'':
        builder.AppendByte('\'');
        break;
      case '"':
        builder.AppendByte('"');
        break;
      case 'x': {
        if (!IsHexDigit(Peek()) || !IsHexDigit(Peek(1))) {
          Error("\\x 后面需要两个十六进制数字");
        }
        const int high = HexValue(Advance());
        const int low = HexValue(Advance());
        builder.AppendByte(static_cast<char>((high << 4) | low));
        break;
      }
      case 'u': {
        std::uint32_t codepoint = ReadHex4();
        // 高代理必须跟一个 \uXXXX 低代理，合并成一个码点
        if (codepoint >= 0xD800U && codepoint <= 0xDBFFU) {
          if (Peek() != '\\' || Peek(1) != 'u') {
            Error("代理对不完整");
          }
          Advance();
          Advance();
          const std::uint32_t low = ReadHex4();
          if (low < 0xDC00U || low > 0xDFFFU) {
            Error("代理对不匹配");
          }
          codepoint =
            0x10000U + ((codepoint - 0xD800U) << 10U) + (low - 0xDC00U);
        } else if (codepoint >= 0xDC00U && codepoint <= 0xDFFFU) {
          Error("孤立的低代理");
        }
        builder.AppendCodepoint(codepoint);
        break;
      }
      default:
        Error(std::string("未知转义: \\") + escaped);
    }
  }
  Token token = Make(TokenKind::StringLiteral, start, startLine, startColumn);
  token.valueIndex = static_cast<std::uint32_t>(out.strings.size());
  out.strings.push_back(builder.Build());
  out.tokens.push_back(token);
}

LexResult Lexer::Tokenize() {
  LexResult out;
  // 经验值：平均每 6 字节一个记号；预留后基本不再扩容
  out.tokens.reserve(sourceText.size() / 6 + 8);
  while (true) {
    SkipWhitespaceAndComments();
    if (AtEnd()) {
      break;
    }

    const std::size_t startLine = line;
    const std::size_t startColumn = column;
    const std::size_t start = cursor;
    const char c = Peek();

    if (IsIdentifierStart(c)) {
      ScanIdentifierOrKeyword(start, startLine, startColumn, out);
      continue;
    }
    if (IsDigit(c)) {
      ScanNumber(start, startLine, startColumn, out);
      continue;
    }
    if (c == '"' || c == '\'') {
      ScanString(start, startLine, startColumn, out);
      continue;
    }

    Advance();
    TokenKind kind = TokenKind::EndOfFile;
    switch (c) {
      case '(':
        kind = TokenKind::LParen;
        break;
      case ')':
        kind = TokenKind::RParen;
        break;
      case '{':
        kind = TokenKind::LBrace;
        break;
      case '}':
        kind = TokenKind::RBrace;
        break;
      case '[':
        kind = TokenKind::LBracket;
        break;
      case ']':
        kind = TokenKind::RBracket;
        break;
      case ',':
        kind = TokenKind::Comma;
        break;
      case ';':
        kind = TokenKind::Semicolon;
        break;
      case ':':
        kind = TokenKind::Colon;
        break;
      case '~':
        kind = TokenKind::Tilde;
        break;
      case '.':
        kind = TokenKind::Dot;
        break;
      case '?':
        kind = Match('.') ? TokenKind::QuestionDot : TokenKind::Question;
        break;
      case '+':
        if (Match('+')) {
          kind = TokenKind::PlusPlus;
        } else {
          kind = Match('=') ? TokenKind::PlusAssign : TokenKind::Plus;
        }
        break;
      case '-':
        if (Match('-')) {
          kind = TokenKind::MinusMinus;
        } else {
          kind = Match('=') ? TokenKind::MinusAssign : TokenKind::Minus;
        }
        break;
      case '*':
        if (Match('*')) {
          kind = TokenKind::StarStar;
        } else {
          kind = Match('=') ? TokenKind::StarAssign : TokenKind::Star;
        }
        break;
      case '/':
        kind = Match('=') ? TokenKind::SlashAssign : TokenKind::Slash;
        break;
      case '%':
        kind = Match('=') ? TokenKind::PercentAssign : TokenKind::Percent;
        break;
      case '=':
        if (Match('=')) {
          kind = Match('=') ? TokenKind::StrictEq : TokenKind::EqEq;
        } else if (Match('>')) {
          kind = TokenKind::Arrow;
        } else {
          kind = TokenKind::Assign;
        }
        break;
      case '!':
        if (Match('=')) {
          kind = Match('=') ? TokenKind::StrictNotEq : TokenKind::NotEq;
        } else {
          kind = TokenKind::Not;
        }
        break;
      case '<':
        if (Match('=')) {
          kind = TokenKind::Le;
        } else {
          kind = Match('<') ? TokenKind::Shl : TokenKind::Lt;
        }
        break;
      case '>':
        if (Match('=')) {
          kind = TokenKind::Ge;
        } else if (Match('>')) {
          kind = Match('>') ? TokenKind::UShr : TokenKind::Shr;
        } else {
          kind = TokenKind::Gt;
        }
        break;
      case '&':
        kind = Match('&') ? TokenKind::AndAnd : TokenKind::Amp;
        break;
      case '|':
        kind = Match('|') ? TokenKind::OrOr : TokenKind::Pipe;
        break;
      case '^':
        kind = TokenKind::Caret;
        break;
      case '@':
        kind = TokenKind::At;
        break;
      default:
        ErrorAt(startLine, startColumn, std::string("非法字符: '") + c + "'");
    }
    out.tokens.push_back(Make(kind, start, startLine, startColumn));
  }

  out.tokens.push_back(Make(TokenKind::EndOfFile, cursor, line, column));
  return out;
}

const char* ToString(TokenKind kind) {
  switch (kind) {
    case TokenKind::EndOfFile:
      return "EOF";
    case TokenKind::IntLiteral:
      return "IntLiteral";
    case TokenKind::FloatLiteral:
      return "FloatLiteral";
    case TokenKind::StringLiteral:
      return "StringLiteral";
    case TokenKind::Identifier:
      return "Identifier";
    case TokenKind::KwLet:
      return "let";
    case TokenKind::KwConst:
      return "const";
    case TokenKind::KwVar:
      return "var";
    case TokenKind::KwFunction:
      return "function";
    case TokenKind::KwReturn:
      return "return";
    case TokenKind::KwYield:
      return "yield";
    case TokenKind::KwIf:
      return "if";
    case TokenKind::KwElse:
      return "else";
    case TokenKind::KwWhile:
      return "while";
    case TokenKind::KwFor:
      return "for";
    case TokenKind::KwBreak:
      return "break";
    case TokenKind::KwContinue:
      return "continue";
    case TokenKind::KwClass:
      return "class";
    case TokenKind::KwExtends:
      return "extends";
    case TokenKind::KwNew:
      return "new";
    case TokenKind::KwThis:
      return "this";
    case TokenKind::KwTrue:
      return "true";
    case TokenKind::KwFalse:
      return "false";
    case TokenKind::KwNull:
      return "null";
    case TokenKind::KwIn:
      return "in";
    case TokenKind::KwOf:
      return "of";
    case TokenKind::LParen:
      return "(";
    case TokenKind::RParen:
      return ")";
    case TokenKind::LBrace:
      return "{";
    case TokenKind::RBrace:
      return "}";
    case TokenKind::LBracket:
      return "[";
    case TokenKind::RBracket:
      return "]";
    case TokenKind::Comma:
      return ",";
    case TokenKind::Semicolon:
      return ";";
    case TokenKind::Colon:
      return ":";
    case TokenKind::Dot:
      return ".";
    case TokenKind::Arrow:
      return "=>";
    case TokenKind::Question:
      return "?";
    case TokenKind::QuestionDot:
      return "?.";
    case TokenKind::Assign:
      return "=";
    case TokenKind::Plus:
      return "+";
    case TokenKind::Minus:
      return "-";
    case TokenKind::Star:
      return "*";
    case TokenKind::Slash:
      return "/";
    case TokenKind::Percent:
      return "%";
    case TokenKind::StarStar:
      return "**";
    case TokenKind::EqEq:
      return "==";
    case TokenKind::NotEq:
      return "!=";
    case TokenKind::StrictEq:
      return "===";
    case TokenKind::StrictNotEq:
      return "!==";
    case TokenKind::Lt:
      return "<";
    case TokenKind::Le:
      return "<=";
    case TokenKind::Gt:
      return ">";
    case TokenKind::Ge:
      return ">=";
    case TokenKind::AndAnd:
      return "&&";
    case TokenKind::OrOr:
      return "||";
    case TokenKind::Not:
      return "!";
    case TokenKind::Amp:
      return "&";
    case TokenKind::Pipe:
      return "|";
    case TokenKind::Caret:
      return "^";
    case TokenKind::Tilde:
      return "~";
    case TokenKind::Shl:
      return "<<";
    case TokenKind::Shr:
      return ">>";
    case TokenKind::UShr:
      return ">>>";
    case TokenKind::PlusAssign:
      return "+=";
    case TokenKind::MinusAssign:
      return "-=";
    case TokenKind::StarAssign:
      return "*=";
    case TokenKind::SlashAssign:
      return "/=";
    case TokenKind::PercentAssign:
      return "%=";
    case TokenKind::PlusPlus:
      return "++";
    case TokenKind::MinusMinus:
      return "--";
    case TokenKind::At:
      return "@";
  }
  return "Unknown";
}

}  // namespace tensorslow::Syntax
