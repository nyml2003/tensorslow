#ifndef TENSORSLOW_LOWERING_LOWERING_H
#define TENSORSLOW_LOWERING_LOWERING_H

#include <string>
#include <string_view>

#include "IR/INode.h"
#include "Syntax/Ast.h"
#include "Syntax/Symbol.h"

namespace tensorslow::Lowering {

/**
 * 把类 JS 语法树降级成现有的 IR 树（返回 Module 节点）。
 *
 * 这一步是"新前端 ↔ 旧后端"的唯一接口：IR 及其后续的 visit/emit
 * 完全不知道源码是 Python 还是类 JS 语法。
 */
[[nodiscard]] IR::INodePtr LowerProgram(
  const Syntax::AstArena& arena,
  Syntax::AstId root,
  const Syntax::NameTable& names,
  const Object::PyStrPtr& moduleName
);

/**
 * 一条龙：源码 → 字节码。
 * 词法 → 语法 → 降级 → IR visit（登记常量/名字）→ emit（生成字节码）。
 */
[[nodiscard]] Object::PyCodePtr CompileJavaScript(
  std::string_view source,
  const std::string& moduleName,
  bool printIntermediate = false
);

}  // namespace tensorslow::Lowering

#endif  // TENSORSLOW_LOWERING_LOWERING_H
