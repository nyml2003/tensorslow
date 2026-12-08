#ifndef TENSORSLOW_SYNTAX_PARSER_H
#define TENSORSLOW_SYNTAX_PARSER_H

#include <cstddef>
#include <initializer_list>
#include <string>
#include <utility>
#include <string_view>
#include <vector>

#include "Collections/InlineArray.h"
#include "Syntax/Ast.h"
#include "Syntax/Token.h"

namespace tensorslow::Syntax {

/**
 * LL(1) 递归下降语法分析器。
 *
 * 每个决策点只看当前记号（`Peek()`），不回溯。
 * 产出的不是指针树，而是 AstArena 里的下标 + 全局 interned 名字，
 * 解析过程中没有"每节点一次 new"。
 */
class Parser {
 public:
  Parser(
    LexResult result,
    std::string_view source,
    NameTable& names,
    AstArena& arena
  )
    : lexResult(std::move(result)), sourceText(source), nameTable(names),
      astArena(arena) {}

  [[nodiscard]] AstId ParseProgram();

 private:
  // 语句
  AstId Statement();
  AstId VarDecl();
  AstId FunctionDecl();
  AstId ClassDecl();
  AstId MethodDecl();
  AstId Block();
  AstId IfStmt();
  AstId WhileStmt();
  AstId ForStmt();
  AstId ReturnStmt();
  AstId ExprStmt();

  // 表达式（由低到高）
  AstId Expression();
  AstId Assignment();
  AstId Conditional();
  AstId BinaryExpr(int minPrecedence);
  AstId Unary();
  AstId Postfix();
  AstId Primary();
  AstId ArrayLiteral();
  AstId ObjectLiteral();
  AstId FunctionExpr();
  AstId NewExpr();
  Collections::InlineArray<AstId, 4> Arguments();
  Collections::InlineArray<Symbol, 4> Parameters();

  AstId Make(AstKind kind, const Token& at);

  // 记号工具
  [[nodiscard]] const Token& Peek(std::size_t offset = 0) const;
  [[nodiscard]] const Token& Previous() const;
  [[nodiscard]] bool Check(TokenKind kind) const;
  [[nodiscard]] bool CheckAny(std::initializer_list<TokenKind> kinds) const;
  bool Match(TokenKind kind);
  const Token& Advance();
  const Token& Expect(TokenKind kind, const char* expected);
  [[noreturn]] void ErrorAt(const Token& at, const std::string& message) const;

  LexResult lexResult;
  std::string_view sourceText;
  std::size_t current = 0;
  NameTable& nameTable;
  AstArena& astArena;
};

}  // namespace tensorslow::Syntax

#endif  // TENSORSLOW_SYNTAX_PARSER_H
