#include "Lowering/Lowering.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "IR/IRHelper.h"
#include "Object/Container/PyList.h"
#include "Object/Core/PyBoolean.h"
#include "Object/Core/PyNone.h"
#include "Object/Number/PyFloat.h"
#include "Object/Number/PyInteger.h"
#include "Object/String/PyString.h"
#include "Syntax/Lexer.h"
#include "Syntax/Parser.h"

namespace tensorslow::Lowering {

namespace {

using Syntax::AstId;
using Syntax::AstKind;
using Syntax::NameTable;
using Syntax::noAst;
using Syntax::TokenKind;

IR::Binary::Operator ToBinaryOperator(TokenKind kind) {
  switch (kind) {
    case TokenKind::KwIn:
      return IR::Binary::Operator::IN_OP;
    case TokenKind::Lt:
      return IR::Binary::Operator::LT;
    case TokenKind::Gt:
      return IR::Binary::Operator::GT;
    case TokenKind::EqEq:
    case TokenKind::StrictEq:
      return IR::Binary::Operator::EQ;
    case TokenKind::Ge:
      return IR::Binary::Operator::GE;
    case TokenKind::Le:
      return IR::Binary::Operator::LE;
    case TokenKind::NotEq:
    case TokenKind::StrictNotEq:
      return IR::Binary::Operator::NE;
    case TokenKind::Plus:
      return IR::Binary::Operator::ADD;
    case TokenKind::Minus:
      return IR::Binary::Operator::SUB;
    case TokenKind::Star:
      return IR::Binary::Operator::MUL;
    case TokenKind::Slash:
      return IR::Binary::Operator::DIV;
    case TokenKind::Percent:
      return IR::Binary::Operator::MOD;
    case TokenKind::Amp:
    case TokenKind::AndAnd:
      return IR::Binary::Operator::AND;
    case TokenKind::Pipe:
    case TokenKind::OrOr:
      return IR::Binary::Operator::OR;
    case TokenKind::Caret:
      return IR::Binary::Operator::XOR;
    case TokenKind::Shl:
      return IR::Binary::Operator::LSHIFT;
    case TokenKind::Shr:
    case TokenKind::UShr:
      return IR::Binary::Operator::RSHIFT;
    case TokenKind::StarStar:
      return IR::Binary::Operator::POWER;
    case TokenKind::At:
      return IR::Binary::Operator::MATMUL;
    default:
      throw std::runtime_error(
        std::string("降级不支持该二元运算符: ") + Syntax::ToString(kind)
      );
  }
}

IR::Unary::Operator ToUnaryOperator(TokenKind kind) {
  switch (kind) {
    case TokenKind::Minus:
      return IR::Unary::Operator::MINUS;
    case TokenKind::Plus:
      return IR::Unary::Operator::PLUS;
    case TokenKind::Not:
      return IR::Unary::Operator::NOT;
    case TokenKind::Tilde:
      return IR::Unary::Operator::INVERT;
    default:
      throw std::runtime_error(
        std::string("降级不支持该一元运算符: ") + Syntax::ToString(kind)
      );
  }
}

/**
 * 类 JS 语法树 → IR 树。
 *
 * 这里要跟旧的 ANTLR Generator 保持同一个约定：IR 节点有一个 "context"
 * （当前代码归属：模块或某个函数），所有子节点的 parent 都指向它。
 * 进入函数体时切换 context，退出时恢复。
 */
class Lowerer {
 public:
  Lowerer(const Syntax::AstArena& arena, const NameTable& names)
    : arena_(arena), names_(names) {}

  IR::INodePtr Program(AstId id, const Object::PyStrPtr& moduleName) {
    auto module =
      std::make_shared<IR::Module>(Object::CreatePyList(), moduleName);
    context_ = module;
    module->SetBody(Block(id));
    return module;
  }

 private:
  [[noreturn]] void Unsupported(AstId id, const char* what) const {
    const auto& node = arena_.Get(id);
    throw std::runtime_error(
      std::to_string(node.line) + ":" + std::to_string(node.column) +
      ": 降级暂不支持 " + what + "（节点 " +
      Syntax::ToString(node.kind) + "）"
    );
  }

  [[nodiscard]] Object::PyStrPtr NameOf(AstId id) const {
    return Object::CreatePyString(std::string(names_.Name(arena_.Get(id).name)));
  }

  [[nodiscard]] AstId Next(AstId id) const {
    return arena_.Get(id).nextSibling;
  }

  // 语句列表（块、函数体、循环体都走这里）
  Object::PyListPtr Block(AstId id) {
    auto statements = Object::CreatePyList();
    for (AstId child = arena_.Get(id).firstChild; child != noAst;
         child = Next(child)) {
      const auto kind = arena_.Get(child).kind;
      if (kind == AstKind::Block) {
        auto inner = Block(child);
        for (Index i = 0; i < inner->Length(); ++i) {
          statements->Append(inner->GetItem(i));
        }
        continue;
      }
      if (kind == AstKind::For) {
        // 经典 for 脱糖成 "init; while (cond) { body; update; }"，
        // 不需要给 IR 增加新节点
        AppendFor(statements, child);
        continue;
      }
      statements->Append(Statement(child));
    }
    return statements;
  }

  IR::INodePtr Statement(AstId id) {
    switch (arena_.Get(id).kind) {
      case AstKind::VarDecl:
        return VarDecl(id);
      case AstKind::FunctionDecl:
        return FunctionDecl(id);
      case AstKind::ExprStmt:
        return ExprStmt(id);
      case AstKind::If:
        return IfStmt(id);
      case AstKind::While:
        return WhileStmt(id);
      case AstKind::Return:
        return ReturnStmt(id);
      case AstKind::Assign:
        // for 的初值/更新是表达式位置的赋值，这里当语句处理
        return Assignment(id);
      case AstKind::ForInOf:
        return ForInOf(id);
      case AstKind::ClassDecl:
        return ClassDecl(id);
      case AstKind::Break:
      case AstKind::Continue:
        Unsupported(id, "break/continue（IR 还没有对应节点）");
      case AstKind::Block:
        Unsupported(id, "独立的块语句");
      default:
        Unsupported(id, "该语句");
    }
  }

  [[nodiscard]] Object::PyListPtr BodyOf(AstId statement) {
    if (arena_.Get(statement).kind == AstKind::Block) {
      return Block(statement);
    }
    auto single = Object::CreatePyList();
    single->Append(Statement(statement));
    return single;
  }

  // for (init; cond; update) body  →  init; while (cond) { body; update; }
  void AppendFor(const Object::PyListPtr& out, AstId id) {
    const AstId init = arena_.Get(id).firstChild;
    const AstId condition = init == noAst ? noAst : Next(init);
    const AstId update = condition == noAst ? noAst : Next(condition);
    const AstId body = update == noAst ? noAst : Next(update);

    if (init != noAst && arena_.Get(init).kind != AstKind::Empty) {
      out->Append(Statement(init));
    }

    IR::INodePtr conditionNode;
    if (condition == noAst || arena_.Get(condition).kind == AstKind::Empty) {
      // for (;;) —— 恒真
      conditionNode = IR::CreateAtom(Object::CreatePyBoolean(true), context_);
    } else {
      conditionNode = Expression(condition);
    }

    auto block = body == noAst ? Object::CreatePyList() : BodyOf(body);
    if (update != noAst && arena_.Get(update).kind != AstKind::Empty) {
      block->Append(Statement(update));
    }
    out->Append(IR::CreateWhileStmt(conditionNode, block, context_));
  }

  // for (const x of items) body → IR 的 ForStmt（target, iter, body）
  IR::INodePtr ForInOf(AstId id) {
    const auto& node = arena_.Get(id);
    const AstId targetId = node.firstChild;
    const AstId iterId = Next(targetId);
    const AstId bodyId = Next(iterId);
    auto target = std::make_shared<IR::Identifier>(NameOf(targetId), context_);
    return IR::CreateForStmt(target, Expression(iterId), BodyOf(bodyId),
                             context_);
  }

  // 类方法：形如 `speak(self, x) { ... }`。
  // self 是显式第一个形参，魔法方法用 Python 名字（__init__ / __str__ ...），
  // 运行时本来就按名字查找，所以这里不需要任何翻译。
  IR::INodePtr MethodDecl(AstId id) {
    const auto& node = arena_.Get(id);
    auto params = Object::CreatePyList();
    for (std::uint32_t i = 0; i < node.paramCount; ++i) {
      params->Append(Object::CreatePyString(
        std::string(names_.Name(arena_.ParamAt(id, i)))
      ));
    }
    const auto funcDef = std::make_shared<IR::FuncDef>(
      NameOf(id), params, Object::CreatePyList(), context_
    );
    auto saved = context_;
    context_ = funcDef;
    funcDef->SetBody(Block(node.firstChild));
    context_ = saved;
    return funcDef;
  }

  IR::INodePtr ClassDecl(AstId id) {
    const auto& node = arena_.Get(id);
    auto bases = Object::CreatePyList();
    if (node.keyCount > 0) {
      bases->Append(IR::CreateIdentifier(
        Object::CreatePyString(std::string(names_.Name(arena_.KeyAt(id, 0)))),
        context_
      ));
    } else {
      bases->Append(IR::CreateIdentifier(Object::CreatePyString("object"),
                                         context_));
    }
    const auto classDef = std::make_shared<IR::ClassDef>(
      NameOf(id), IR::CreateList(bases, context_), context_
    );
    // 类体里的方法要归属到类自己的 code
    auto saved = context_;
    context_ = classDef;
    auto body = Object::CreatePyList();
    for (AstId member = node.firstChild; member != noAst;
         member = Next(member)) {
      if (arena_.Get(member).kind != AstKind::MethodDecl) {
        Unsupported(member, "类体里的非方法成员（字段声明）");
      }
      body->Append(MethodDecl(member));
    }
    classDef->SetBody(body);
    context_ = saved;
    return classDef;
  }

  IR::INodePtr VarDecl(AstId id) {
    auto target = std::make_shared<IR::Identifier>(NameOf(id), context_);
    const AstId initial = arena_.Get(id).firstChild;
    IR::INodePtr value;
    if (initial == noAst) {
      value = IR::CreateAtom(Object::CreatePyNone(), context_);
    } else {
      value = Expression(initial);
    }
    return std::make_shared<IR::AssignStmt>(target, value, context_);
  }

  IR::INodePtr FunctionDecl(AstId id) {
    const auto& node = arena_.Get(id);
    auto params = Object::CreatePyList();
    for (std::uint32_t i = 0; i < node.paramCount; ++i) {
      params->Append(Object::CreatePyString(
        std::string(names_.Name(arena_.ParamAt(id, i)))
      ));
    }
    const auto funcDef =
      std::make_shared<IR::FuncDef>(NameOf(id), params, Object::CreatePyList(),
                                    context_);
    // 进函数体时把 context 切到函数自身，退出时恢复
    auto saved = context_;
    context_ = funcDef;
    funcDef->SetBody(Block(node.firstChild));
    context_ = saved;
    return funcDef;
  }

  IR::INodePtr ExprStmt(AstId id) {
    const AstId content = arena_.Get(id).firstChild;
    if (arena_.Get(content).kind == AstKind::Assign) {
      return Assignment(content);
    }
    return std::make_shared<IR::ExprStmt>(Expression(content), context_);
  }

  // 复合赋值（+= 等）没有 IR 节点，脱糖成 x = x <op> value
  [[nodiscard]] IR::INodePtr CompoundValue(AstId targetId, TokenKind op,
                                           AstId valueId) {
    TokenKind binaryOp = TokenKind::Plus;
    switch (op) {
      case TokenKind::PlusAssign:
        binaryOp = TokenKind::Plus;
        break;
      case TokenKind::MinusAssign:
        binaryOp = TokenKind::Minus;
        break;
      case TokenKind::StarAssign:
        binaryOp = TokenKind::Star;
        break;
      case TokenKind::SlashAssign:
        binaryOp = TokenKind::Slash;
        break;
      case TokenKind::PercentAssign:
        binaryOp = TokenKind::Percent;
        break;
      default:
        Unsupported(targetId, "该复合赋值运算符");
    }
    return IR::CreateBinary(
      ToBinaryOperator(binaryOp), Expression(targetId), Expression(valueId),
      context_
    );
  }

  IR::INodePtr Assignment(AstId id) {
    const AstId targetId = arena_.Get(id).firstChild;
    const AstId valueId = Next(targetId);
    const auto targetKind = arena_.Get(targetId).kind;
    const auto op = arena_.Get(id).op;
    if (op != TokenKind::Assign) {
      // 目标如果是成员/下标，需要重新求值一次目标表达式
      auto value = CompoundValue(targetId, op, valueId);
      if (targetKind == AstKind::Ident) {
        auto target =
          std::make_shared<IR::Identifier>(NameOf(targetId), context_);
        return std::make_shared<IR::AssignStmt>(target, value, context_);
      }
      if (targetKind == AstKind::Member) {
        return std::make_shared<IR::AssignStmt>(Expression(targetId), value,
                                                context_);
      }
      Unsupported(targetId, "该复合赋值目标");
    }
    if (targetKind == AstKind::Ident) {
      auto target = std::make_shared<IR::Identifier>(NameOf(targetId), context_);
      return std::make_shared<IR::AssignStmt>(target, Expression(valueId),
                                              context_);
    }
    if (targetKind == AstKind::Member) {
      return std::make_shared<IR::AssignStmt>(Expression(targetId),
                                              Expression(valueId), context_);
    }
    if (targetKind == AstKind::Index || targetKind == AstKind::Slice) {
      // a[i] = v / a[i, j] = v / a[1:3] = v 都复用取值侧的表达式构造，
      // 得到 BINARY_SUBSCR，再交给 AssignStmt 走 STORE_SUBSCR
      return std::make_shared<IR::AssignStmt>(Expression(targetId),
                                              Expression(valueId), context_);
    }
    Unsupported(targetId, "该赋值目标");
  }

  IR::INodePtr IfStmt(AstId id) {
    const AstId condition = arena_.Get(id).firstChild;
    const AstId thenBlock = Next(condition);
    const AstId elseBlock = Next(thenBlock);
    auto empty = Object::CreatePyList();
    return IR::CreateIfStmt(
      Expression(condition), Block(thenBlock),
      elseBlock == noAst ? Object::CreatePyList() : Block(elseBlock), empty,
      empty, context_
    );
  }

  IR::INodePtr WhileStmt(AstId id) {
    const AstId condition = arena_.Get(id).firstChild;
    const AstId body = Next(condition);
    return IR::CreateWhileStmt(Expression(condition), Block(body), context_);
  }

  IR::INodePtr ReturnStmt(AstId id) {
    const AstId content = arena_.Get(id).firstChild;
    IR::INodePtr value;
    if (content == noAst) {
      value = IR::CreateAtom(Object::CreatePyNone(), context_);
    } else {
      value = Expression(content);
    }
    return IR::CreateReturnStmt(value, context_);
  }

  // 多维下标里的一个 part：普通表达式，或 start:stop:step 切片
  [[nodiscard]] IR::INodePtr PartOf(AstId id) {
    if (arena_.Get(id).kind != AstKind::SlicePart) {
      return Expression(id);
    }
    auto elements = Object::CreatePyList();
    for (AstId child = arena_.Get(id).firstChild; child != noAst;
         child = Next(child)) {
      if (arena_.Get(child).kind == AstKind::Empty) {
        elements->Append(IR::CreateAtom(Object::CreatePyNone(), context_));
      } else {
        elements->Append(Expression(child));
      }
    }
    return IR::CreateSlice(elements, context_);
  }

  IR::INodePtr Expression(AstId id) {
    const auto& node = arena_.Get(id);
    switch (node.kind) {
      case AstKind::IntLit:
        return IR::CreateAtom(Object::CreatePyInteger(node.intValue), context_);
      case AstKind::FloatLit:
        return IR::CreateAtom(Object::CreatePyFloat(node.floatValue), context_);
      case AstKind::StrLit:
        return IR::CreateAtom(
          Object::CreatePyString(arena_.StringAt(id).ToStdString()), context_
        );
      case AstKind::BoolLit:
        return IR::CreateAtom(Object::CreatePyBoolean(node.flag != 0), context_);
      case AstKind::NullLit:
        return IR::CreateAtom(Object::CreatePyNone(), context_);
      case AstKind::Ident:
        return std::make_shared<IR::Identifier>(NameOf(id), context_);
      case AstKind::Unary:
        return std::make_shared<IR::Unary>(
          ToUnaryOperator(node.op), Expression(node.firstChild), context_
        );
      case AstKind::Binary:
      case AstKind::Logical: {
        const AstId leftId = node.firstChild;
        const AstId rightId = Next(leftId);
        // 与 null 的比较必须是身份比较：值比较会调用 Klass::eq，
        // 而 Matrix 之类并没有与 None 的值比较语义（会直接抛错）
        const bool involvesNull =
          arena_.Get(leftId).kind == AstKind::NullLit ||
          arena_.Get(rightId).kind == AstKind::NullLit;
        if (involvesNull) {
          switch (node.op) {
            case TokenKind::EqEq:
            case TokenKind::StrictEq:
              return IR::CreateBinary(IR::Binary::Operator::IS,
                                      Expression(leftId), Expression(rightId),
                                      context_);
            case TokenKind::NotEq:
            case TokenKind::StrictNotEq:
              return IR::CreateBinary(IR::Binary::Operator::IS_NOT,
                                      Expression(leftId), Expression(rightId),
                                      context_);
            default:
              break;
          }
        }
        return IR::CreateBinary(
          ToBinaryOperator(node.op), Expression(leftId), Expression(rightId),
          context_
        );
      }
      case AstKind::Call: {
        auto callee = Expression(node.firstChild);
        auto args = Object::CreatePyList();
        for (AstId argument = Next(node.firstChild); argument != noAst;
             argument = Next(argument)) {
          args->Append(Expression(argument));
        }
        return IR::CreateFunctionCall(callee, args, context_);
      }
      case AstKind::Member:
        return IR::CreateMemberAccess(
          Expression(node.firstChild),
          Object::CreatePyString(std::string(names_.Name(node.name))),
          context_
        );
      case AstKind::Slice: {
        // a[1:3] 的 IR 形态是 BINARY_SUBSCR(a, slice(1, 3, None))：
        // 先造切片对象，再对容器做下标（与旧 Generator 一致）
        auto object = Expression(node.firstChild);
        auto elements = Object::CreatePyList();
        for (AstId part = Next(node.firstChild); part != noAst;
             part = Next(part)) {
          if (arena_.Get(part).kind == AstKind::Empty) {
            elements->Append(IR::CreateAtom(Object::CreatePyNone(), context_));
          } else {
            elements->Append(Expression(part));
          }
        }
        return IR::CreateBinary(
          IR::Binary::Operator::SUBSCR, object,
          IR::CreateSlice(elements, context_), context_
        );
      }
      case AstKind::Index: {
        // 下标取值走 BINARY_SUBSCR（IR::Slice 是 a[1:4] 那种切片对象）
        auto object = Expression(node.firstChild);
        if (node.op != TokenKind::Comma) {
          return IR::CreateBinary(
            IR::Binary::Operator::SUBSCR, object,
            Expression(Next(node.firstChild)), context_
          );
        }
        // 多维下标：a[i, j] → BINARY_SUBSCR(a, List[i, j])
        auto parts = Object::CreatePyList();
        for (AstId part = Next(node.firstChild); part != noAst;
             part = Next(part)) {
          parts->Append(PartOf(part));
        }
        return IR::CreateBinary(
          IR::Binary::Operator::SUBSCR, object,
          std::make_shared<IR::List>(parts, context_), context_
        );
      }
      case AstKind::ArrayLit: {
        auto elements = Object::CreatePyList();
        for (AstId element = node.firstChild; element != noAst;
             element = Next(element)) {
          elements->Append(Expression(element));
        }
        return std::make_shared<IR::List>(elements, context_);
      }
      case AstKind::ObjectLit: {
        auto keys = Object::CreatePyList();
        auto values = Object::CreatePyList();
        AstId value = node.firstChild;
        for (std::uint32_t i = 0; i < node.keyCount && value != noAst; ++i) {
          // 注意：IR::Map 的键会被 emit 成字节码，必须是 IR 节点（Atom），
          // 不能直接放 PyString，否则 as<INode>() 拿到空指针会崩
          keys->Append(IR::CreateAtom(
            Object::CreatePyString(std::string(names_.Name(arena_.KeyAt(id, i)))),
            context_
          ));
          values->Append(Expression(value));
          value = Next(value);
        }
        return IR::CreateMap(keys, values, context_);
      }
      case AstKind::Yield: {
        const AstId content = node.firstChild;
        if (content == noAst || arena_.Get(content).kind == AstKind::Empty) {
          return IR::CreateYieldExpr(
            IR::CreateAtom(Object::CreatePyNone(), context_), context_
          );
        }
        return IR::CreateYieldExpr(Expression(content), context_);
      }
      case AstKind::Assign:
        Unsupported(id, "表达式位置的赋值");
      case AstKind::Conditional:
        Unsupported(id, "三元表达式");
      case AstKind::ThisExpr:
        Unsupported(id, "this");
      case AstKind::FuncExpr:
        Unsupported(id, "函数表达式");
      case AstKind::NewExpr:
        Unsupported(id, "new");
      default:
        Unsupported(id, "该表达式");
    }
  }

  const Syntax::AstArena& arena_;
  const NameTable& names_;
  IR::INodePtr context_;
};

}  // namespace

IR::INodePtr LowerProgram(
  const Syntax::AstArena& arena,
  AstId root,
  const NameTable& names,
  const Object::PyStrPtr& moduleName
) {
  Lowerer lowerer(arena, names);
  return lowerer.Program(root, moduleName);
}

Object::PyCodePtr CompileJavaScript(
  std::string_view source,
  const std::string& moduleName,
  bool printIntermediate
) {
  NameTable names;
  Syntax::LexResult lexResult;
  {
    Syntax::Lexer lexer(source, names);
    lexResult = lexer.Tokenize();
  }
  Syntax::AstArena arena;
  Syntax::Parser parser(std::move(lexResult), source, names, arena);
  const AstId root = parser.ParseProgram();

  auto module =
    LowerProgram(arena, root, names, Object::CreatePyString(moduleName));
  if (printIntermediate) {
    module->print();
  }

  auto codeList = Object::CreatePyList();
  module->visit(codeList);
  module->emit(codeList);
  return IR::GetCodeFromList(codeList, module);
}

}  // namespace tensorslow::Lowering
