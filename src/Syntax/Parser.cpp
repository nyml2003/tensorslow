#include "Syntax/Parser.h"

#include <initializer_list>
#include <stdexcept>
#include <utility>

namespace tensorslow::Syntax {

namespace {

// 二元运算符优先级（数值越大结合越紧），0 表示不是二元运算符
int BinaryPrecedence(TokenKind kind) {
  switch (kind) {
    case TokenKind::OrOr:
      return 1;
    case TokenKind::AndAnd:
      return 2;
    case TokenKind::Pipe:
      return 3;
    case TokenKind::Caret:
      return 4;
    case TokenKind::Amp:
      return 5;
    case TokenKind::EqEq:
    case TokenKind::NotEq:
    case TokenKind::StrictEq:
    case TokenKind::StrictNotEq:
      return 6;
    case TokenKind::Lt:
    case TokenKind::Le:
    case TokenKind::Gt:
    case TokenKind::Ge:
    case TokenKind::KwIn:
      return 7;
    case TokenKind::Shl:
    case TokenKind::Shr:
    case TokenKind::UShr:
      return 8;
    case TokenKind::Plus:
    case TokenKind::Minus:
      return 9;
    case TokenKind::Star:
    case TokenKind::Slash:
    case TokenKind::Percent:
    case TokenKind::At:
      return 10;
    case TokenKind::StarStar:
      return 11;
    default:
      return 0;
  }
}

// 幂运算右结合：2 ** 3 ** 2 == 2 ** (3 ** 2)
bool IsRightAssociative(TokenKind kind) { return kind == TokenKind::StarStar; }

bool IsLogicalOperator(TokenKind kind) {
  return kind == TokenKind::OrOr || kind == TokenKind::AndAnd;
}

bool IsAssignOperator(TokenKind kind) {
  switch (kind) {
    case TokenKind::Assign:
    case TokenKind::PlusAssign:
    case TokenKind::MinusAssign:
    case TokenKind::StarAssign:
    case TokenKind::SlashAssign:
    case TokenKind::PercentAssign:
      return true;
    default:
      return false;
  }
}

}  // namespace

// -------------------------------
// 记号工具
// -------------------------------

const Token& Parser::Peek(std::size_t offset) const {
  const std::size_t index = current + offset;
  if (index >= lexResult.tokens.size()) {
    return lexResult.tokens.back();
  }
  return lexResult.tokens[index];
}

const Token& Parser::Previous() const { return lexResult.tokens[current - 1]; }

bool Parser::Check(TokenKind kind) const { return Peek().kind == kind; }

bool Parser::CheckAny(std::initializer_list<TokenKind> kinds) const {
  for (const auto kind : kinds) {
    if (Check(kind)) {
      return true;
    }
  }
  return false;
}

bool Parser::Match(TokenKind kind) {
  if (!Check(kind)) {
    return false;
  }
  Advance();
  return true;
}

const Token& Parser::Advance() {
  if (current + 1 < lexResult.tokens.size()) {
    current += 1;
  }
  return lexResult.tokens[current - 1];
}

const Token& Parser::Expect(TokenKind kind, const char* expected) {
  if (!Check(kind)) {
    ErrorAt(
      Peek(), std::string("期望 ") + expected + "，但遇到 '" +
                ToString(Peek().kind) + "'"
    );
  }
  return Advance();
}

void Parser::ErrorAt(const Token& at, const std::string& message) const {
  throw std::runtime_error(
    std::to_string(at.line) + ":" + std::to_string(at.column) + ": " + message
  );
}

AstId Parser::Make(AstKind kind, const Token& at) {
  return astArena.Create(kind, at);
}

// -------------------------------
// 程序与语句
// -------------------------------

AstId Parser::ParseProgram() {
  // 节点数不会超过记号数，一次预留到位
  astArena.Reserve(lexResult.tokens.size());
  const AstId program = Make(AstKind::Program, Peek());
  while (!Check(TokenKind::EndOfFile)) {
    astArena.AppendChild(program, Statement());
  }
  return program;
}

AstId Parser::Statement() {
  switch (Peek().kind) {
    case TokenKind::KwLet:
    case TokenKind::KwConst:
    case TokenKind::KwVar:
      return VarDecl();
    case TokenKind::KwFunction:
      return FunctionDecl();
    case TokenKind::KwClass:
      return ClassDecl();
    case TokenKind::LBrace:
      return Block();
    case TokenKind::KwIf:
      return IfStmt();
    case TokenKind::KwWhile:
      return WhileStmt();
    case TokenKind::KwFor:
      return ForStmt();
    case TokenKind::KwReturn:
      return ReturnStmt();
    case TokenKind::KwBreak: {
      const Token token = Advance();
      const AstId id = Make(AstKind::Break, token);
      Expect(TokenKind::Semicolon, "';'");
      return id;
    }
    case TokenKind::KwContinue: {
      const Token token = Advance();
      const AstId id = Make(AstKind::Continue, token);
      Expect(TokenKind::Semicolon, "';'");
      return id;
    }
    default:
      return ExprStmt();
  }
}

AstId Parser::VarDecl() {
  const Token keyword = Advance();  // let / const / var
  const AstId id = Make(AstKind::VarDecl, keyword);
  astArena.SetName(id, Expect(TokenKind::Identifier, "变量名").valueIndex);
  if (Match(TokenKind::Assign)) {
    astArena.AppendChild(id, Expression());
  }
  Expect(TokenKind::Semicolon, "';'");
  return id;
}

Collections::InlineArray<Symbol, 4> Parser::Parameters() {
  Expect(TokenKind::LParen, "'('");
  Collections::InlineArray<Symbol, 4> params;
  if (!Check(TokenKind::RParen)) {
    do {
      params.PushBack(
        Expect(TokenKind::Identifier, "形参名").valueIndex
      );
    } while (Match(TokenKind::Comma));
  }
  Expect(TokenKind::RParen, "')'");
  return params;
}

AstId Parser::FunctionDecl() {
  const Token keyword = Advance();
  const AstId id = Make(AstKind::FunctionDecl, keyword);
  astArena.SetName(
    id, Expect(TokenKind::Identifier, "函数名").valueIndex
  );
  astArena.SetParams(id, Parameters().View());
  astArena.AppendChild(id, Block());
  return id;
}

AstId Parser::ClassDecl() {
  const Token keyword = Advance();
  const AstId id = Make(AstKind::ClassDecl, keyword);
  astArena.SetName(id, Expect(TokenKind::Identifier, "类名").valueIndex);
  if (Match(TokenKind::KwExtends)) {
    const Symbol super = Expect(TokenKind::Identifier, "父类名").valueIndex;
    astArena.SetKeys(id, std::span<const Symbol>(&super, 1));
  }
  Expect(TokenKind::LBrace, "'{'");
  while (!Check(TokenKind::RBrace) && !Check(TokenKind::EndOfFile)) {
    if (!Check(TokenKind::Identifier)) {
      ErrorAt(Peek(), "类体里只能是方法声明，形如 `speak() { ... }`");
    }
    astArena.AppendChild(id, MethodDecl());
  }
  Expect(TokenKind::RBrace, "'}'");
  return id;
}

// 方法声明：`name(params) { ... }`，不给 function 关键字
AstId Parser::MethodDecl() {
  const Token name = Advance();  // Identifier
  const AstId id = Make(AstKind::MethodDecl, name);
  astArena.SetName(id, name.valueIndex);
  astArena.SetParams(id, Parameters().View());
  astArena.AppendChild(id, Block());
  return id;
}

AstId Parser::Block() {
  const Token brace = Advance();  // '{'
  const AstId id = Make(AstKind::Block, brace);
  while (!Check(TokenKind::RBrace) && !Check(TokenKind::EndOfFile)) {
    astArena.AppendChild(id, Statement());
  }
  Expect(TokenKind::RBrace, "'}'");
  return id;
}

AstId Parser::IfStmt() {
  const Token keyword = Advance();
  const AstId id = Make(AstKind::If, keyword);
  Expect(TokenKind::LParen, "'('");
  astArena.AppendChild(id, Expression());
  Expect(TokenKind::RParen, "')'");
  astArena.AppendChild(id, Statement());
  if (Match(TokenKind::KwElse)) {
    astArena.AppendChild(id, Statement());
  }
  return id;
}

AstId Parser::WhileStmt() {
  const Token keyword = Advance();
  const AstId id = Make(AstKind::While, keyword);
  Expect(TokenKind::LParen, "'('");
  astArena.AppendChild(id, Expression());
  Expect(TokenKind::RParen, "')'");
  astArena.AppendChild(id, Statement());
  return id;
}

AstId Parser::ForStmt() {
  const Token keyword = Advance();  // for
  Expect(TokenKind::LParen, "'('");

  // for (;;)
  if (Match(TokenKind::Semicolon)) {
    const AstId id = Make(AstKind::For, keyword);
    astArena.AppendChild(id, Make(AstKind::Empty, keyword));
    if (!Check(TokenKind::Semicolon)) {
      astArena.AppendChild(id, Expression());
    } else {
      astArena.AppendChild(id, Make(AstKind::Empty, keyword));
    }
    Expect(TokenKind::Semicolon, "';'");
    if (!Check(TokenKind::RParen)) {
      astArena.AppendChild(id, Expression());
    } else {
      astArena.AppendChild(id, Make(AstKind::Empty, keyword));
    }
    Expect(TokenKind::RParen, "')'");
    astArena.AppendChild(id, Statement());
    return id;
  }

  // 声明式初值
  if (CheckAny({TokenKind::KwLet, TokenKind::KwConst, TokenKind::KwVar})) {
    const Token declKeyword = Advance();
    const Symbol name = Expect(TokenKind::Identifier, "变量名").valueIndex;
    if (CheckAny({TokenKind::KwOf, TokenKind::KwIn})) {
      const TokenKind op = Advance().kind;
      const AstId id = Make(AstKind::ForInOf, keyword);
      astArena.SetOp(id, op);
      const AstId target = Make(AstKind::Ident, declKeyword);
      astArena.SetName(target, name);
      astArena.AppendChild(id, target);
      astArena.AppendChild(id, Expression());
      Expect(TokenKind::RParen, "')'");
      astArena.AppendChild(id, Statement());
      return id;
    }
    const AstId init = Make(AstKind::VarDecl, declKeyword);
    astArena.SetName(init, name);
    if (Match(TokenKind::Assign)) {
      astArena.AppendChild(init, Expression());
    }
    Expect(TokenKind::Semicolon, "';'");
    const AstId id = Make(AstKind::For, keyword);
    astArena.AppendChild(id, init);
    if (!Check(TokenKind::Semicolon)) {
      astArena.AppendChild(id, Expression());
    } else {
      astArena.AppendChild(id, Make(AstKind::Empty, keyword));
    }
    Expect(TokenKind::Semicolon, "';'");
    if (!Check(TokenKind::RParen)) {
      astArena.AppendChild(id, Expression());
    } else {
      astArena.AppendChild(id, Make(AstKind::Empty, keyword));
    }
    Expect(TokenKind::RParen, "')'");
    astArena.AppendChild(id, Statement());
    return id;
  }

  // 表达式初值；也可能是 for (x of y)
  const AstId init = Expression();
  if (CheckAny({TokenKind::KwOf, TokenKind::KwIn})) {
    const TokenKind op = Advance().kind;
    const AstId id = Make(AstKind::ForInOf, keyword);
    astArena.SetOp(id, op);
    astArena.AppendChild(id, init);
    astArena.AppendChild(id, Expression());
    Expect(TokenKind::RParen, "')'");
    astArena.AppendChild(id, Statement());
    return id;
  }
  Expect(TokenKind::Semicolon, "';'");
  const AstId id = Make(AstKind::For, keyword);
  astArena.AppendChild(id, init);
  if (!Check(TokenKind::Semicolon)) {
    astArena.AppendChild(id, Expression());
  } else {
    astArena.AppendChild(id, Make(AstKind::Empty, keyword));
  }
  Expect(TokenKind::Semicolon, "';'");
  if (!Check(TokenKind::RParen)) {
    astArena.AppendChild(id, Expression());
  } else {
    astArena.AppendChild(id, Make(AstKind::Empty, keyword));
  }
  Expect(TokenKind::RParen, "')'");
  astArena.AppendChild(id, Statement());
  return id;
}

AstId Parser::ReturnStmt() {
  const Token keyword = Advance();
  const AstId id = Make(AstKind::Return, keyword);
  if (!Check(TokenKind::Semicolon)) {
    astArena.AppendChild(id, Expression());
  }
  Expect(TokenKind::Semicolon, "';'");
  return id;
}

AstId Parser::ExprStmt() {
  const AstId id = Make(AstKind::ExprStmt, Peek());
  astArena.AppendChild(id, Expression());
  Expect(TokenKind::Semicolon, "';'");
  return id;
}

// -------------------------------
// 表达式
// -------------------------------

AstId Parser::Expression() { return Assignment(); }

AstId Parser::Assignment() {
  const AstId target = Conditional();
  if (!IsAssignOperator(Peek().kind)) {
    return target;
  }
  const Token opToken = Advance();
  const AstId id = Make(AstKind::Assign, opToken);
  astArena.SetOp(id, opToken.kind);
  astArena.AppendChild(id, target);
  astArena.AppendChild(id, Assignment());  // 右结合
  return id;
}

AstId Parser::Conditional() {
  const AstId condition = BinaryExpr(1);
  if (!Match(TokenKind::Question)) {
    return condition;
  }
  const AstId id = Make(AstKind::Conditional, Previous());
  astArena.AppendChild(id, condition);
  astArena.AppendChild(id, Assignment());
  Expect(TokenKind::Colon, "':'");
  astArena.AppendChild(id, Conditional());  // 右结合
  return id;
}

AstId Parser::BinaryExpr(int minPrecedence) {
  AstId left = Unary();
  while (true) {
    const int precedence = BinaryPrecedence(Peek().kind);
    if (precedence == 0 || precedence < minPrecedence) {
      break;
    }
    const Token opToken = Advance();
    // 左结合递归 precedence+1；右结合保持同一级别
    const AstId right =
      BinaryExpr(IsRightAssociative(opToken.kind) ? precedence
                                                  : precedence + 1);
    const AstId id = Make(
      IsLogicalOperator(opToken.kind) ? AstKind::Logical : AstKind::Binary,
      opToken
    );
    astArena.SetOp(id, opToken.kind);
    astArena.AppendChild(id, left);
    astArena.AppendChild(id, right);
    left = id;
  }
  return left;
}

AstId Parser::Unary() {
  if (CheckAny(
        {TokenKind::Not, TokenKind::Minus, TokenKind::Plus, TokenKind::Tilde}
      )) {
    const Token opToken = Advance();
    const AstId id = Make(AstKind::Unary, opToken);
    astArena.SetOp(id, opToken.kind);
    astArena.AppendChild(id, Unary());
    return id;
  }
  return Postfix();
}

AstId Parser::Postfix() {
  AstId expr = Primary();
  while (true) {
    if (Match(TokenKind::LParen)) {
      const AstId id = Make(AstKind::Call, Previous());
      astArena.AppendChild(id, expr);
      if (!Check(TokenKind::RParen)) {
        do {
          astArena.AppendChild(id, Expression());
        } while (Match(TokenKind::Comma));
      }
      Expect(TokenKind::RParen, "')'");
      expr = id;
      continue;
    }
    if (Match(TokenKind::LBracket)) {
      const Token open = Previous();
      // 下标列表：a[i] / a[start:stop:step] / a[i, j] / a[:, -1]
      std::vector<AstId> parts;
      bool sawSlice = false;
      do {
        AstId start = noAst;
        if (!Check(TokenKind::Colon) && !Check(TokenKind::Comma) &&
            !Check(TokenKind::RBracket)) {
          start = Expression();
        }
        if (Match(TokenKind::Colon)) {
          sawSlice = true;
          AstId stop = noAst;
          if (!Check(TokenKind::Colon) && !Check(TokenKind::Comma) &&
              !Check(TokenKind::RBracket)) {
            stop = Expression();
          }
          AstId step = noAst;
          if (Match(TokenKind::Colon) && !Check(TokenKind::Comma) &&
              !Check(TokenKind::RBracket)) {
            step = Expression();
          }
          const AstId part = Make(AstKind::SlicePart, open);
          astArena.AppendChild(
            part, start == noAst ? Make(AstKind::Empty, open) : start
          );
          astArena.AppendChild(
            part, stop == noAst ? Make(AstKind::Empty, open) : stop
          );
          astArena.AppendChild(
            part, step == noAst ? Make(AstKind::Empty, open) : step
          );
          parts.push_back(part);
        } else {
          if (start == noAst) {
            ErrorAt(open, "下标不能为空");
          }
          parts.push_back(start);
        }
      } while (Match(TokenKind::Comma));
      Expect(TokenKind::RBracket, "']'");

      if (parts.size() == 1 && !sawSlice) {
        const AstId id = Make(AstKind::Index, open);
        astArena.AppendChild(id, expr);
        astArena.AppendChild(id, parts[0]);
        expr = id;
        continue;
      }
      if (parts.size() == 1) {
        // 单维切片：沿用 Slice 形态
        // 注意：必须先收集子节点再挂载——AppendChild 会改写 nextSibling，
        // 边遍历边挂载会让循环只走一步
        const AstId part = parts[0];
        std::vector<AstId> sliceChildren;
        for (AstId child = astArena.Get(part).firstChild; child != noAst;
             child = astArena.Get(child).nextSibling) {
          sliceChildren.push_back(child);
        }
        const AstId id = Make(AstKind::Slice, open);
        astArena.AppendChild(id, expr);
        for (const AstId child : sliceChildren) {
          astArena.AppendChild(id, child);
        }
        expr = id;
        continue;
      }
      // 多维下标：Index 带多个 part，op 用 Comma 标记
      const AstId id = Make(AstKind::Index, open);
      astArena.SetOp(id, TokenKind::Comma);
      astArena.AppendChild(id, expr);
      for (const AstId part : parts) {
        astArena.AppendChild(id, part);
      }
      expr = id;
      continue;
    }
    if (CheckAny({TokenKind::Dot, TokenKind::QuestionDot})) {
      const Token opToken = Advance();
      const AstId id = Make(AstKind::Member, opToken);
      astArena.SetOp(id, opToken.kind);
      astArena.AppendChild(id, expr);
      astArena.SetName(
        id, Expect(TokenKind::Identifier, "成员名").valueIndex
      );
      expr = id;
      continue;
    }
    break;
  }
  return expr;
}

AstId Parser::Primary() {
  const Token token = Peek();
  switch (token.kind) {
    case TokenKind::IntLiteral: {
      Advance();
      const AstId id = Make(AstKind::IntLit, token);
      astArena.SetInt(id, lexResult.integers[token.valueIndex]);
      return id;
    }
    case TokenKind::FloatLiteral: {
      Advance();
      const AstId id = Make(AstKind::FloatLit, token);
      astArena.SetFloat(id, lexResult.floats[token.valueIndex]);
      return id;
    }
    case TokenKind::StringLiteral: {
      Advance();
      const AstId id = Make(AstKind::StrLit, token);
      astArena.SetString(id, lexResult.strings[token.valueIndex]);
      return id;
    }
    case TokenKind::KwTrue:
    case TokenKind::KwFalse: {
      Advance();
      const AstId id = Make(AstKind::BoolLit, token);
      astArena.SetBool(id, token.kind == TokenKind::KwTrue);
      return id;
    }
    case TokenKind::KwNull:
      Advance();
      return Make(AstKind::NullLit, token);
    case TokenKind::KwThis:
      Advance();
      return Make(AstKind::ThisExpr, token);
    case TokenKind::Identifier: {
      Advance();
      const AstId id = Make(AstKind::Ident, token);
      astArena.SetName(id, token.valueIndex);
      return id;
    }
    case TokenKind::LParen: {
      Advance();
      const AstId expr = Expression();
      if (!Match(TokenKind::Comma)) {
        Expect(TokenKind::RParen, "')'");
        return expr;
      }
      // 元组字面量 `(a, b)`：本语言没有元组，按列表处理
      // （`Zeros((3, 3))` 这类把 shape 打包传参的写法因此可用）
      const AstId id = Make(AstKind::ArrayLit, token);
      astArena.AppendChild(id, expr);
      while (!Check(TokenKind::RParen)) {
        astArena.AppendChild(id, Expression());
        if (!Match(TokenKind::Comma)) {
          break;
        }
      }
      Expect(TokenKind::RParen, "')'");
      return id;
    }
    case TokenKind::LBracket:
      return ArrayLiteral();
    case TokenKind::LBrace:
      return ObjectLiteral();
    case TokenKind::KwFunction:
      return FunctionExpr();
    case TokenKind::KwNew:
      return NewExpr();
    case TokenKind::KwYield: {
      const Token keyword = Advance();
      const AstId id = Make(AstKind::Yield, keyword);
      // yield 后面若没有表达式，用 Empty 占位
      if (Check(TokenKind::Semicolon) || Check(TokenKind::RParen) ||
          Check(TokenKind::RBracket) || Check(TokenKind::Comma) ||
          Check(TokenKind::EndOfFile)) {
        astArena.AppendChild(id, Make(AstKind::Empty, keyword));
      } else {
        astArena.AppendChild(id, Expression());
      }
      return id;
    }
    default:
      ErrorAt(
        token,
        "期望表达式，但遇到 '" + std::string(ToString(token.kind)) + "'"
      );
  }
}

AstId Parser::ArrayLiteral() {
  const Token bracket = Advance();  // '['
  const AstId id = Make(AstKind::ArrayLit, bracket);
  if (!Check(TokenKind::RBracket)) {
    do {
      astArena.AppendChild(id, Expression());
    } while (Match(TokenKind::Comma));
  }
  Expect(TokenKind::RBracket, "']'");
  return id;
}

AstId Parser::ObjectLiteral() {
  const Token brace = Advance();  // '{'
  const AstId id = Make(AstKind::ObjectLit, brace);
  Collections::InlineArray<Symbol, 4> keys;
  if (!Check(TokenKind::RBrace)) {
    do {
      const Token key = Peek();
      if (Check(TokenKind::Identifier)) {
        keys.PushBack(Advance().valueIndex);
      } else if (Check(TokenKind::StringLiteral)) {
        const Token stringToken = Advance();
        keys.PushBack(
          nameTable.Intern(lexResult.strings[stringToken.valueIndex].View())
        );
      } else if (Check(TokenKind::IntLiteral)) {
        const Token intToken = Advance();
        keys.PushBack(nameTable.Intern(
          std::to_string(lexResult.integers[intToken.valueIndex])
        ));
      } else {
        ErrorAt(key, "对象字面量的键必须是标识符、字符串或整数");
      }
      Expect(TokenKind::Colon, "':'");
      astArena.AppendChild(id, Expression());
    } while (Match(TokenKind::Comma));
  }
  astArena.SetKeys(id, keys.View());
  Expect(TokenKind::RBrace, "'}'");
  return id;
}

AstId Parser::FunctionExpr() {
  const Token keyword = Advance();  // function
  const AstId id = Make(AstKind::FuncExpr, keyword);
  if (Check(TokenKind::Identifier)) {
    astArena.SetName(id, Advance().valueIndex);
  }
  astArena.SetParams(id, Parameters().View());
  astArena.AppendChild(id, Block());
  return id;
}

AstId Parser::NewExpr() {
  const Token keyword = Advance();  // new
  const AstId id = Make(AstKind::NewExpr, keyword);
  astArena.SetName(id, Expect(TokenKind::Identifier, "类名").valueIndex);
  const auto arguments = Arguments();
  for (std::size_t i = 0; i < arguments.Size(); ++i) {
    astArena.AppendChild(id, arguments[i]);
  }
  return id;
}

Collections::InlineArray<AstId, 4> Parser::Arguments() {
  Expect(TokenKind::LParen, "'('");
  Collections::InlineArray<AstId, 4> arguments;
  if (!Check(TokenKind::RParen)) {
    do {
      arguments.PushBack(Expression());
    } while (Match(TokenKind::Comma));
  }
  Expect(TokenKind::RParen, "')'");
  return arguments;
}

}  // namespace tensorslow::Syntax
