#include "Object/Number/PyInteger.h"

#include <array>
#include <utility>
#include "ByteCode/ByteCode.h"
#include "Collections/Integer/IntegerHelper.h"
#include "Collections/String/BytesHelper.h"
#include "Object/Container/PyList.h"
#include "Object/Core/PyBoolean.h"
#include "Object/Core/PyType.h"
#include "Object/Number/PyFloat.h"
#include "Object/String/PyBytes.h"
#include "Object/String/PyString.h"

namespace tensorslow::Object {

namespace {
// 小整数缓存（同 CPython 的 [-5, 256]）：循环计数器、下标、小范围运算结果
// 绝大多数都落在这个区间，缓存后每次运算省掉一次 PyInteger 堆分配。
constexpr int64_t smallIntMin = -5;
constexpr int64_t smallIntMax = 256;
constexpr std::size_t smallIntCount =
  static_cast<std::size_t>(smallIntMax - smallIntMin + 1);

// 注意：这里只缓存“没有被语言层暴露为可变”的 PyInteger；
// 解释器里所有算术都是产生新对象，不会原地修改，所以共享是安全的。
const std::array<PyIntPtr, smallIntCount>& SmallIntCache() {
  static const std::array<PyIntPtr, smallIntCount> cache = [] {
    std::array<PyIntPtr, smallIntCount> arr{};
    for (int64_t v = smallIntMin; v <= smallIntMax; ++v) {
      arr[static_cast<std::size_t>(v - smallIntMin)] =
        std::make_shared<PyInteger>(Collections::CreateIntegerWithI64(v));
    }
    return arr;
  }();
  return cache;
}

PyIntPtr SmallIntOrNull(int64_t value) {
  if (value < smallIntMin || value > smallIntMax) {
    return nullptr;
  }
  return SmallIntCache()[static_cast<std::size_t>(value - smallIntMin)];
}
}  // namespace

PyIntPtr CreatePyInteger(Collections::Integer value) {
  int64_t small = 0;
  if (value.TryToI64(small)) {
    if (auto cached = SmallIntOrNull(small); cached != nullptr) {
      return cached;
    }
  }
  // move：原实现这里是一次多余的 parts 深拷贝
  return std::make_shared<PyInteger>(std::move(value));
}

PyIntPtr CreatePyInteger(uint64_t value) {
  if (value <= static_cast<uint64_t>(smallIntMax)) {
    if (auto cached = SmallIntOrNull(static_cast<int64_t>(value));
        cached != nullptr) {
      return cached;
    }
  }
  return std::make_shared<PyInteger>(Collections::CreateIntegerWithU64(value));
}

PyIntPtr CreatePyInteger(int64_t value) {
  if (auto cached = SmallIntOrNull(value); cached != nullptr) {
    return cached;
  }
  return std::make_shared<PyInteger>(Collections::CreateIntegerWithI64(value));
}


namespace {
// 两个操作数都能装进 int64 时，直接按 int64 计算，跳过 Collections::Integer
// 大整数路径（那条路每次运算都要分配并拷贝一次 List<uint32_t>）。
#if defined(__GNUC__) || defined(__clang__)
#define TS_ADD_OVERFLOW(a, b, r) __builtin_add_overflow((a), (b), (r))
#define TS_SUB_OVERFLOW(a, b, r) __builtin_sub_overflow((a), (b), (r))
#define TS_MUL_OVERFLOW(a, b, r) __builtin_mul_overflow((a), (b), (r))
#else
#define TS_ADD_OVERFLOW(a, b, r) (1)
#define TS_SUB_OVERFLOW(a, b, r) (1)
#define TS_MUL_OVERFLOW(a, b, r) (1)
#endif

bool FastOperands(
  const PyIntPtr& lhs, const PyIntPtr& rhs, int64_t& a, int64_t& b
) {
  return lhs->TryToI64(a) && rhs->TryToI64(b);
}
}  // namespace

void IntegerKlass::Initialize() {
  InitKlass(CreatePyString("int")->as<PyString>(), Self());
}

PyObjPtr IntegerKlass::init(const PyObjPtr& klass, const PyObjPtr& args) {
  if (klass->as<PyType>()->Owner() != Self()) {
    throw std::runtime_error("PyInteger::init(): klass is not an integer");
  }
  auto argList = args->as<PyList>();
  if (argList->Length() == 0) {
    return CreatePyInteger(Collections::CreateIntegerZero());
  }
  if (argList->Length() != 1) {
    throw std::runtime_error(
      "PyInteger::init(): args must be a list with one element"
    );
  }
  auto value = argList->GetItem(0);
  if (value->is(IntegerKlass::Self())) {
    return value;
  }
  if (value->is(StringKlass::Self())) {
    auto str = value->as<PyString>();
    return CreatePyInteger(Collections::CreateIntegerWithString(str->Value()));
  }
  if (value->is(FloatKlass::Self())) {
    auto floatValue = value->as<PyFloat>()->Value();
    return CreatePyInteger(
      Collections::CreateIntegerWithU64(static_cast<uint64_t>(floatValue))
    );
  }
  throw std::runtime_error("PyInteger::init(): value is not an integer");
}

PyObjPtr IntegerKlass::add(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::add(): lhs or rhs is not an integer");
  }
  auto left = lhs->as<PyInteger>();
  auto right = rhs->as<PyInteger>();
  int64_t a = 0;
  int64_t b = 0;
  int64_t sum = 0;
  if (FastOperands(left, right, a, b) && TS_ADD_OVERFLOW(a, b, &sum) == 0) {
    return CreatePyInteger(sum);
  }
  return CreatePyInteger(left->value.Add(right->value));
}

PyObjPtr IntegerKlass::sub(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::sub(): lhs or rhs is not an integer");
  }
  auto left = lhs->as<PyInteger>();
  auto right = rhs->as<PyInteger>();
  int64_t a = 0;
  int64_t b = 0;
  int64_t diff = 0;
  if (FastOperands(left, right, a, b) && TS_SUB_OVERFLOW(a, b, &diff) == 0) {
    return CreatePyInteger(diff);
  }
  return CreatePyInteger(left->value.Subtract(right->value));
}

PyObjPtr IntegerKlass::mul(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::mul(): lhs or rhs is not an integer");
  }
  auto left = lhs->as<PyInteger>();
  auto right = rhs->as<PyInteger>();
  int64_t a = 0;
  int64_t b = 0;
  int64_t product = 0;
  if (FastOperands(left, right, a, b) && TS_MUL_OVERFLOW(a, b, &product) == 0) {
    return CreatePyInteger(product);
  }
  return CreatePyInteger(left->value.Multiply(right->value));
}

PyObjPtr IntegerKlass::floordiv(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error(
      "PyInteger::floordiv(): lhs or rhs is not an integer"
    );
  }
  auto left = lhs->as<PyInteger>();
  auto right = rhs->as<PyInteger>();
  return CreatePyInteger(left->value.Divide(right->value));
}

PyObjPtr IntegerKlass::truediv(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::div(): lhs or rhs is not an integer");
  }
  auto left = static_cast<double>(lhs->as<PyInteger>()->ToU64());
  auto right = static_cast<double>(rhs->as<PyInteger>()->ToU64());
  return CreatePyFloat(left / right);
}

PyObjPtr IntegerKlass::mod(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::mod(): lhs or rhs is not an integer");
  }
  auto left = lhs->as<PyInteger>();
  auto right = rhs->as<PyInteger>();
  return CreatePyInteger(left->value.Modulo(right->value));
}

PyObjPtr IntegerKlass::pow(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::pow(): lhs or rhs is not an integer");
  }
  auto left = lhs->as<PyInteger>();
  auto right = rhs->as<PyInteger>();
  return CreatePyInteger(left->value.Power(right->value));
}

PyObjPtr IntegerKlass::pos(const PyObjPtr& obj) {
  if (!obj->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::pos(): obj is not an integer");
  }
  return obj;
}

PyObjPtr IntegerKlass::neg(const PyObjPtr& obj) {
  if (!obj->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::neg(): obj is not an integer");
  }
  auto integer = obj->as<PyInteger>();
  return CreatePyInteger(integer->value.Negate());
}

PyObjPtr IntegerKlass::boolean(const PyObjPtr& obj) {
  if (!obj->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::boolean(): obj is not an integer");
  }
  auto integer = obj->as<PyInteger>();
  return CreatePyBoolean(!integer->value.IsZero());
}

PyObjPtr IntegerKlass::hash(const PyObjPtr& obj) {
  if (!obj->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::hash(): obj is not an integer");
  }
  if (obj->as<PyInteger>()->IsBigNumber()) {
    return CreatePyInteger(
      Collections::CreateIntegerWithU64(reinterpret_cast<uint64_t>(obj.get()))
    );
  }
  return obj;
}

PyObjPtr IntegerKlass::_and_(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  return lhs->boolean()->_and_(rhs);
}

PyObjPtr IntegerKlass::_or_(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  return lhs->boolean()->_or_(rhs);
}

PyObjPtr IntegerKlass::_xor_(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::_xor_(): lhs or rhs is not an integer"
    );
  }
  auto left = lhs->as<PyInteger>();
  auto right = rhs->as<PyInteger>();
  return CreatePyInteger(left->value.BitWiseXor(right->value));
}

PyObjPtr IntegerKlass::invert(const PyObjPtr& obj) {
  if (!obj->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::invert(): obj is not an integer");
  }
  auto integer = obj->as<PyInteger>();
  return CreatePyInteger(integer->value.BitWiseNot());
}

PyObjPtr IntegerKlass::lshift(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::lshift(): lhs or rhs is not an integer"
    );
  }
  auto left = lhs->as<PyInteger>();
  auto right = rhs->as<PyInteger>();
  return CreatePyInteger(left->value.LeftShift(right->value));
}

PyObjPtr IntegerKlass::rshift(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::rshift(): lhs or rhs is not an integer"
    );
  }
  auto left = lhs->as<PyInteger>();
  auto right = rhs->as<PyInteger>();
  return CreatePyInteger(left->value.RightShift(right->value));
}
PyObjPtr IntegerKlass::repr(const PyObjPtr& obj) {
  if (!obj->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::repr(): obj is not an integer");
  }
  auto integer = obj->as<PyInteger>();
  return CreatePyString((integer->value).ToString());
}
PyObjPtr IntegerKlass::str(const PyObjPtr& obj) {
  return repr(obj);
}

PyObjPtr IntegerKlass::lt(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::gt(): lhs or rhs is not an integer");
  }
  auto left = lhs->as<PyInteger>();
  auto right = rhs->as<PyInteger>();
  int64_t a = 0;
  int64_t b = 0;
  if (FastOperands(left, right, a, b)) {
    return CreatePyBoolean(a < b);
  }
  return CreatePyBoolean(left->value.LessThan(right->value));
}

PyObjPtr IntegerKlass::eq(const PyObjPtr& lhs, const PyObjPtr& rhs) {
  if (!lhs->is(IntegerKlass::Self()) || !rhs->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::eq(): lhs or rhs is not an integer");
  }
  auto left = lhs->as<PyInteger>();
  auto right = rhs->as<PyInteger>();
  return CreatePyBoolean(left->value.Equal(right->value));
}

PyObjPtr IntegerKlass::_serialize_(const PyObjPtr& obj) {
  if (!obj->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::_serialize_(): obj is not an integer");
  }
  auto integer = obj->as<PyInteger>();
  if (integer->value.IsZero()) {
    return CreatePyBytes(Collections::Serialize(Literal::ZERO));
  }
  Collections::StringBuilder bytes(Collections::Serialize(Literal::INTEGER));
  bytes.Append(Collections::Serialize(integer->value));
  return CreatePyBytes(bytes.ToString());
}

bool PyInteger::LessThan(const PyObjPtr& other) const {
  if (!other->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::LessThan(): other is not an integer");
  }
  auto otherInteger = other->as<PyInteger>();
  return value.LessThan(otherInteger->value);
}

bool PyInteger::Equal(const PyObjPtr& other) const {
  if (!other->is(IntegerKlass::Self())) {
    throw std::runtime_error("PyInteger::Equal(): other is not an integer");
  }
  auto otherInteger = other->as<PyInteger>();
  return value.Equal(otherInteger->value);
}

}  // namespace tensorslow::Object