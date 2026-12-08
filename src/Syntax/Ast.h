#ifndef TENSORSLOW_SYNTAX_AST_H
#define TENSORSLOW_SYNTAX_AST_H

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Collections/Utf8String.h"
#include "Syntax/Symbol.h"
#include "Syntax/Token.h"

namespace tensorslow::Syntax {

enum class AstKind : std::uint8_t {
  // 语句
  Program,
  VarDecl,
  FunctionDecl,
  MethodDecl,
  ClassDecl,
  Block,
  If,
  While,
  For,
  ForInOf,
  Return,
  Break,
  Continue,
  ExprStmt,
  // 表达式
  IntLit,
  FloatLit,
  StrLit,
  BoolLit,
  NullLit,
  ThisExpr,
  Ident,
  Unary,
  Binary,
  Logical,
  Assign,
  Conditional,
  Call,
  Member,
  Index,
  Slice,
  SlicePart,
  ArrayLit,
  ObjectLit,
  FuncExpr,
  NewExpr,
  Yield,
  // 占位：for 循环里可缺省的初值/条件/更新
  Empty,
};

// AST 节点用 arena 里的下标表示，不是指针
using AstId = std::uint32_t;

inline constexpr AstId noAst = 0xFFFFFFFFU;

/**
 * 一个 AST 节点，刻意压到 48 字节。
 *
 * 关键设计：
 *  - **孩子用 firstChild/nextSibling 链表**，而不是 vector/unique_ptr：
 *    不需要为每个节点单独分配，节点在 arena 里连续存放，遍历密度高。
 *  - **名字用 interned Symbol**（4 字节），不再内联 std::string（32 字节）。
 *  - 形参、对象字面量的键、字符串字面量的值都放 arena 的侧表，
 *    节点只存 (first,count) 或下标。
 */
struct AstNode {
  AstKind kind = AstKind::Program;
  TokenKind op = TokenKind::EndOfFile;
  Symbol name = noSymbol;
  AstId firstChild = noAst;
  AstId lastChild = noAst;
  AstId nextSibling = noAst;
  std::uint32_t line = 0;
  std::uint32_t column = 0;
  std::uint32_t firstParam = 0;
  std::uint32_t paramCount = 0;
  std::uint32_t firstKey = 0;
  std::uint32_t keyCount = 0;
  std::uint32_t stringIndex = 0;
  std::uint32_t flag = 0;  // BoolLit 的值 / 是否有字符串
  union {
    std::int64_t intValue;
    double floatValue;
  };
};

/**
 * 节点池：所有 AST 节点连续存放，整棵树一次性释放。
 * 解析过程中不再有"每节点一次 new"。
 */
class AstArena {
 public:
  void Reserve(std::size_t nodeCount) { nodePool.reserve(nodeCount); }

  AstId Create(AstKind kind, const Token& at);

  void AppendChild(AstId parent, AstId child);

  void SetName(AstId id, Symbol name);
  void SetOp(AstId id, TokenKind op);
  void SetInt(AstId id, std::int64_t value);
  void SetFloat(AstId id, double value);
  void SetBool(AstId id, bool value);
  void SetString(AstId id, const Collections::Utf8String& value);
  void SetParams(AstId id, std::span<const Symbol> params);
  void SetKeys(AstId id, std::span<const Symbol> keys);

  [[nodiscard]] AstNode& Get(AstId id) { return nodePool[id]; }
  [[nodiscard]] const AstNode& Get(AstId id) const { return nodePool[id]; }
  [[nodiscard]] const Collections::Utf8String& StringAt(AstId id) const;
  [[nodiscard]] Symbol ParamAt(AstId id, std::uint32_t index) const;
  [[nodiscard]] Symbol KeyAt(AstId id, std::uint32_t index) const;
  [[nodiscard]] std::size_t NodeCount() const { return nodePool.size(); }

 private:
  std::vector<AstNode> nodePool;
  std::vector<Symbol> paramPool;
  std::vector<Symbol> keyPool;
  std::vector<Collections::Utf8String> stringPool;
};

// S-表达式形式的转储，测试断言用
[[nodiscard]] std::string Dump(
  const AstArena& arena,
  AstId root,
  const NameTable& names
);

[[nodiscard]] const char* ToString(AstKind kind);

}  // namespace tensorslow::Syntax

#endif  // TENSORSLOW_SYNTAX_AST_H
