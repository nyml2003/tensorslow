#ifndef TENSORSLOW_OBJECT_COMMON_H
#define TENSORSLOW_OBJECT_COMMON_H

#include <memory>


namespace tensorslow::Object {

class Klass;
// Klass 的生命周期是“函数内 static”，永不释放，这里只是非拥有指针。
using KlassPtr = Klass*;

class PyObject;
using PyObjPtr = std::shared_ptr<PyObject>;
class PyString;
using PyStrPtr = std::shared_ptr<PyString>;
class PyList;
using PyListPtr = std::shared_ptr<PyList>;
class PyDictionary;
using PyDictPtr = std::shared_ptr<PyDictionary>;
class PyType;
using PyTypePtr = std::shared_ptr<PyType>;
class PyInteger;
using PyIntPtr = std::shared_ptr<PyInteger>;

}  // namespace tensorslow::Object

#endif  // TENSORSLOW_OBJECT_COMMON_H
