#include "Syntax/Ast.h"

#include <string>

namespace tensorslow::Syntax {

// -------------------------------
// AstArena
// -------------------------------

AstId AstArena::Create(AstKind kind, const Token& at) {
  AstNode node;
  node.kind = kind;
  node.line = static_cast<std::uint32_t>(at.line);
  node.column = static_cast<std::uint32_t>(at.column);
  nodePool.push_back(node);
  return static_cast<AstId>(nodePool.size() - 1);
}

void AstArena::AppendChild(AstId parent, AstId child) {
  if (child == noAst) {
    return;
  }
  auto& parentNode = nodePool[parent];
  nodePool[child].nextSibling = noAst;
  if (parentNode.firstChild == noAst) {
    parentNode.firstChild = child;
  } else {
    nodePool[parentNode.lastChild].nextSibling = child;
  }
  parentNode.lastChild = child;
}

void AstArena::SetName(AstId id, Symbol name) { nodePool[id].name = name; }

void AstArena::SetOp(AstId id, TokenKind op) { nodePool[id].op = op; }

void AstArena::SetInt(AstId id, std::int64_t value) {
  nodePool[id].intValue = value;
}

void AstArena::SetFloat(AstId id, double value) {
  nodePool[id].floatValue = value;
}

void AstArena::SetBool(AstId id, bool value) {
  nodePool[id].flag = value ? 1U : 0U;
}

void AstArena::SetString(AstId id, const Collections::Utf8String& value) {
  nodePool[id].stringIndex = static_cast<std::uint32_t>(stringPool.size());
  nodePool[id].flag = 1;
  stringPool.push_back(value);
}

void AstArena::SetParams(AstId id, std::span<const Symbol> params) {
  auto& node = nodePool[id];
  node.firstParam = static_cast<std::uint32_t>(paramPool.size());
  node.paramCount = static_cast<std::uint32_t>(params.size());
  paramPool.insert(paramPool.end(), params.begin(), params.end());
}

void AstArena::SetKeys(AstId id, std::span<const Symbol> keys) {
  auto& node = nodePool[id];
  node.firstKey = static_cast<std::uint32_t>(keyPool.size());
  node.keyCount = static_cast<std::uint32_t>(keys.size());
  keyPool.insert(keyPool.end(), keys.begin(), keys.end());
}

const Collections::Utf8String& AstArena::StringAt(AstId id) const {
  return stringPool[nodePool[id].stringIndex];
}

Symbol AstArena::ParamAt(AstId id, std::uint32_t index) const {
  return paramPool[nodePool[id].firstParam + index];
}

Symbol AstArena::KeyAt(AstId id, std::uint32_t index) const {
  return keyPool[nodePool[id].firstKey + index];
}

// -------------------------------
// Dump
// -------------------------------

namespace {

void DumpNode(
  const AstArena& arena,
  AstId id,
  const NameTable& names,
  std::string& out
);

void DumpChildren(
  const AstArena& arena,
  AstId id,
  const NameTable& names,
  std::string& out
) {
  for (AstId child = arena.Get(id).firstChild; child != noAst;
       child = arena.Get(child).nextSibling) {
    out += ' ';
    DumpNode(arena, child, names, out);
  }
}

void DumpNode(
  const AstArena& arena,
  AstId id,
  const NameTable& names,
  std::string& out
) {
  const AstNode& node = arena.Get(id);
  switch (node.kind) {
    case AstKind::Program:
      out += "(program";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::VarDecl:
      out += "(var " + std::string(names.Name(node.name));
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::FunctionDecl: {
      out += "(func " + std::string(names.Name(node.name)) + " (params";
      for (std::uint32_t i = 0; i < node.paramCount; ++i) {
        out += ' ';
        out += names.Name(arena.ParamAt(id, i));
      }
      out += ')';
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    }
    case AstKind::MethodDecl: {
      out += "(method " + std::string(names.Name(node.name)) + " (params";
      for (std::uint32_t i = 0; i < node.paramCount; ++i) {
        out += ' ';
        out += names.Name(arena.ParamAt(id, i));
      }
      out += ')';
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    }
    case AstKind::ClassDecl:
      out += "(class " + std::string(names.Name(node.name));
      if (node.keyCount > 0) {
        out += " extends " + std::string(names.Name(arena.KeyAt(id, 0)));
      }
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::Block:
      out += "(block";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::If:
      out += "(if";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::While:
      out += "(while";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::For:
      out += "(for";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::ForInOf:
      out += node.op == TokenKind::KwIn ? "(for-in" : "(for-of";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::Return:
      out += "(return";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::Break:
      out += "(break)";
      break;
    case AstKind::Continue:
      out += "(continue)";
      break;
    case AstKind::ExprStmt:
      out += "(expr";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::IntLit:
      out += std::to_string(node.intValue);
      break;
    case AstKind::FloatLit:
      out += std::to_string(node.floatValue);
      break;
    case AstKind::StrLit:
      out += '"';
      out += arena.StringAt(id).ToStdString();
      out += '"';
      break;
    case AstKind::BoolLit:
      out += node.flag != 0 ? "true" : "false";
      break;
    case AstKind::NullLit:
      out += "null";
      break;
    case AstKind::ThisExpr:
      out += "this";
      break;
    case AstKind::Ident:
      out += names.Name(node.name);
      break;
    case AstKind::Unary:
      out += "(";
      out += ToString(node.op);
      out += ' ';
      DumpNode(arena, node.firstChild, names, out);
      out += ')';
      break;
    case AstKind::Binary:
    case AstKind::Logical:
      out += "(";
      out += ToString(node.op);
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::Assign:
      out += "(";
      out += ToString(node.op);
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::Conditional:
      out += "(?:";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::Call:
      out += "(call";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::Member:
      out += "(";
      out += ToString(node.op);
      out += " #" + std::string(names.Name(node.name));
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::Index:
      out += "([]";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::Slice:
      out += "(slice";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::SlicePart:
      out += "(part";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::ArrayLit:
      out += "(array";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::ObjectLit: {
      out += "(obj";
      AstId child = node.firstChild;
      for (std::uint32_t i = 0; i < node.keyCount && child != noAst; ++i) {
        out += " (" + std::string(names.Name(arena.KeyAt(id, i))) + ' ';
        DumpNode(arena, child, names, out);
        out += ')';
        child = arena.Get(child).nextSibling;
      }
      out += ')';
      break;
    }
    case AstKind::FuncExpr: {
      out += "(fn (params";
      for (std::uint32_t i = 0; i < node.paramCount; ++i) {
        out += ' ';
        out += names.Name(arena.ParamAt(id, i));
      }
      out += ')';
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    }
    case AstKind::NewExpr:
      out += "(new " + std::string(names.Name(node.name));
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::Yield:
      out += "(yield";
      DumpChildren(arena, id, names, out);
      out += ')';
      break;
    case AstKind::Empty:
      out += '_';
      break;
  }
}

}  // namespace

std::string Dump(const AstArena& arena, AstId root, const NameTable& names) {
  std::string out;
  DumpNode(arena, root, names, out);
  return out;
}

const char* ToString(AstKind kind) {
  switch (kind) {
    case AstKind::Program:
      return "Program";
    case AstKind::VarDecl:
      return "VarDecl";
    case AstKind::FunctionDecl:
      return "FunctionDecl";
    case AstKind::MethodDecl:
      return "MethodDecl";
    case AstKind::ClassDecl:
      return "ClassDecl";
    case AstKind::Block:
      return "Block";
    case AstKind::If:
      return "If";
    case AstKind::While:
      return "While";
    case AstKind::For:
      return "For";
    case AstKind::ForInOf:
      return "ForInOf";
    case AstKind::Return:
      return "Return";
    case AstKind::Break:
      return "Break";
    case AstKind::Continue:
      return "Continue";
    case AstKind::ExprStmt:
      return "ExprStmt";
    case AstKind::IntLit:
      return "IntLit";
    case AstKind::FloatLit:
      return "FloatLit";
    case AstKind::StrLit:
      return "StrLit";
    case AstKind::BoolLit:
      return "BoolLit";
    case AstKind::NullLit:
      return "NullLit";
    case AstKind::ThisExpr:
      return "ThisExpr";
    case AstKind::Ident:
      return "Ident";
    case AstKind::Unary:
      return "Unary";
    case AstKind::Binary:
      return "Binary";
    case AstKind::Logical:
      return "Logical";
    case AstKind::Assign:
      return "Assign";
    case AstKind::Conditional:
      return "Conditional";
    case AstKind::Call:
      return "Call";
    case AstKind::Member:
      return "Member";
    case AstKind::Index:
      return "Index";
    case AstKind::Slice:
      return "Slice";
    case AstKind::SlicePart:
      return "SlicePart";
    case AstKind::ArrayLit:
      return "ArrayLit";
    case AstKind::ObjectLit:
      return "ObjectLit";
    case AstKind::FuncExpr:
      return "FuncExpr";
    case AstKind::NewExpr:
      return "NewExpr";
    case AstKind::Yield:
      return "Yield";
    case AstKind::Empty:
      return "Empty";
  }
  return "Unknown";
}

}  // namespace tensorslow::Syntax
