#ifndef TENSORSLOW_BUILTIN_FUNCTION_H
#define TENSORSLOW_BUILTIN_FUNCTION_H

#include "Object/Core/PyObject.h"
#include "Object/Object.h"

namespace tensorslow::Function {
Object::PyObjPtr Identity(const Object::PyObjPtr& args);
Object::PyObjPtr RandInt(const Object::PyObjPtr& args);
Object::PyObjPtr Sleep(const Object::PyObjPtr& args);
Object::PyObjPtr Input(const Object::PyObjPtr& args);
auto ReadFile(const Object::PyObjPtr& args) noexcept -> Object::PyObjPtr;
// auto Coroutine(const Object::PyObjPtr& args) noexcept -> Object::PyObjPtr;
Object::PyObjPtr Normal(const Object::PyObjPtr& args);
Object::PyObjPtr Shuffle(const Object::PyObjPtr& args);
void DebugPrint(const Object::PyObjPtr& obj);
Object::PyObjPtr Print(const Object::PyObjPtr& args);
Object::PyObjPtr Len(const Object::PyObjPtr& args);

// 整除：类 JS 语法里 // 是注释，所以整除用内建函数 intdiv(a, b)
Object::PyObjPtr IntDiv(const Object::PyObjPtr& args);
Object::PyObjPtr Next(const Object::PyObjPtr& args);
Object::PyObjPtr Iter(const Object::PyObjPtr& args);
Object::PyObjPtr Time(const Object::PyObjPtr& args);
Object::PyObjPtr Range(const Object::PyObjPtr& args);
Object::PyObjPtr Type(const Object::PyObjPtr& args);
Object::PyObjPtr BuildClass(const Object::PyObjPtr& args);
auto LogisticLoss(const Object::PyObjPtr& args) noexcept -> Object::PyObjPtr;
auto LogisticLossDerivative(const Object::PyObjPtr& args
) noexcept -> Object::PyObjPtr;
auto Sum(const Object::PyObjPtr& args) noexcept -> Object::PyObjPtr;
auto Log(const Object::PyObjPtr& args) noexcept -> Object::PyObjPtr;
auto SoftMax(const Object::PyObjPtr& args) noexcept -> Object::PyObjPtr;
auto Max(const Object::PyObjPtr& args) noexcept -> Object::PyObjPtr;
auto ArgMax(const Object::PyObjPtr& args) noexcept -> Object::PyObjPtr;
auto Hash(const Object::PyObjPtr& args) noexcept -> Object::PyObjPtr;
}  // namespace tensorslow::Function

#endif