//
// Created by venty on 2025/5/13.
//

#ifndef TENSORSLOW_ENGINE_INIT_H
#define TENSORSLOW_ENGINE_INIT_H

#include "Collections/String/BytesHelper.h"
#include "IR/IRHelper.h"
#include "Lowering/Lowering.h"
#include "Object/Runtime/PyCode.h"
#include "Object/Runtime/PyFrame.h"
#include "Runtime/BinaryFileParser.h"
#include "Runtime/VirtualMachine.h"
#include "Tools/Config/Config.h"
#include "Tools/Config/Schema.h"
#include "Tools/Terminal/Terminal.h"
#include "Tools/Terminal/VerboseTerminal.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace tensorslow {

void DefineOption() {
  Schema::Accept({
    OptionConvention(
      "file",
      [](const std::string& value) {
        if (value.empty()) {
          return false;
        }
        const bool exists = std::filesystem::exists(value);
        const std::string extension =
          std::filesystem::path(value).extension().string();
        const bool supported = extension == ".js" || extension == ".pyc";
        return exists && supported && std::filesystem::is_regular_file(value);
      },
      "", "单文件模式，指定要解析的文件（.js 源码或 .pyc 字节码）"
    ),
    OptionConvention(
      "show_bc",
      [](const std::string& value) { return value == "true" || value.empty(); },
      "true", "是否显示生成的 code object"
    ),
    OptionConvention(
      "show_ir",
      [](const std::string& value) { return value == "true" || value.empty(); },
      "true", "是否显示中间代码树"
    ),
    OptionConvention(
      "show_result",
      [](const std::string& value) { return value == "true" || value.empty(); },
      "true", "是否直接输出结果"
    ),
    OptionConvention(
      "compile",
      [](const std::string& value) { return value == "true" || value.empty(); },
      "true", "是否编译成字节码"
    ),
    OptionConvention(
      "interpret",
      [](const std::string& value) { return value == "true" || value.empty(); },
      "true", "是否直接解释执行源代码"
    ),
    OptionConvention(
      "interpret_bytecode",
      [](const std::string& value) { return value == "true" || value.empty(); },
      "true", "是否解释执行字节码"
    ),
    OptionConvention(
      "source", [](const std::string& value) { return !value.empty(); }, "",
      "字符串模式，指定要解析的源代码字符串"
    ),
    OptionConvention(
      "verbose",
      [](const std::string& value) {
        if (value.empty()) {
          return true;
        }
        return value == "true";
      },
      "true", "开启调试模式，逐指令打印栈帧"
    ),
  });
}

void ValidateOptions() {
  const int modeCount = Config::Has("interpret") + Config::Has("compile") +
                        Config::Has("interpret_bytecode");
  if (modeCount != 1) {
    ConsoleTerminal::get_instance().error(
      "错误: 必须指定且只能指定一个执行方式：--interpret、--compile 或 "
      "--interpret_bytecode"
    );
    Schema::PrintUsage();
    exit(1);
  }

  if (!(Config::Has("file") ^ Config::Has("source"))) {
    ConsoleTerminal::get_instance().error(
      "错误: 必须指定且只能指定一个来源：--file 或 --source"
    );
    Schema::PrintUsage();
    exit(1);
  }

  if (Config::Has("source") && Config::Has("interpret_bytecode")) {
    ConsoleTerminal::get_instance().error(
      "错误: 当使用 --source 时，不能启用 --interpret_bytecode 模式"
    );
    Schema::PrintUsage();
    exit(1);
  }

  if (!Config::Has("file")) {
    return;
  }

  std::string extension =
    std::filesystem::path(Config::Get("file")).extension().string();
  std::transform(
    extension.begin(), extension.end(), extension.begin(), ::tolower
  );
  const std::string mode = Config::Has("interpret")         ? "interpret"
                           : Config::Has("interpret_bytecode")
                             ? "interpret_bytecode"
                             : "compile";
  const std::string expected =
    mode == "interpret_bytecode" ? ".pyc" : ".js";
  if (extension != expected) {
    ConsoleTerminal::get_instance().error(
      "错误: " + mode + " 模式要求文件扩展名为 " + expected +
      "，但当前文件为: " + extension
    );
    Schema::PrintUsage();
    exit(1);
  }
}

void InitRuntimeSupport() {
  Object::LoadBootstrapClasses();
  Object::LoadRuntimeSupportClasses();
  IR::RegisterIRClasses();
}

std::string ReadSourceText() {
  if (Config::Has("file")) {
    std::ifstream file(Config::Get("file"));
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
  }
  return Config::Get("source");
}

// 类 JS 源码 → 词法/语法/降级 → 字节码
Object::PyCodePtr Compile(const std::string& source, const std::string& moduleName) {
  auto code = Lowering::CompileJavaScript(
    source, moduleName, Config::Has("show_ir")
  );
  if (Config::Has("show_bc")) {
    Object::PrintCode(code);
  }
  return code;
}

void Interpret(const tensorslow::Object::PyCodePtr& code) {
  if (Config::Has("verbose")) {
    VerboseTerminal::get_instance().switch_strategy(
      std::make_unique<ProxyTerminalStrategy>(&VerboseTerminal::get_instance())
    );
  }
  try {
    tensorslow::Runtime::VirtualMachine::Run(code);
  } catch (const std::exception& e) {
    PrintFrame(tensorslow::Runtime::VirtualMachine::Instance().CurrentFrame());
    ConsoleTerminal::get_instance().error(e.what());
    throw;
  }
}

std::string ModuleName() {
  return Config::Has("file") ? Config::Get("file") : "temporaryModule";
}

void HandleInterpret() {
  auto code = Compile(ReadSourceText(), ModuleName());
  Interpret(code);
}

void HandleInterpretBytecode() {
  tensorslow::Runtime::BinaryFileParser parser(Config::Get("file"));
  auto code = parser.Parse();
  Interpret(code);
}

void HandleCompile() {
  auto code = Compile(ReadSourceText(), ModuleName());
  if (!Config::Has("file")) {
    throw std::runtime_error("--compile 需要 --file");
  }
  auto data = code->_serialize_()->as<tensorslow::Object::PyBytes>();
  const auto& bytes = data->Value();
  auto writePath =
    std::filesystem::path(Config::Get("file")).replace_extension(".pyc");
  tensorslow::Collections::Write(bytes, writePath.string());
}

}  // namespace tensorslow

#endif  // TENSORSLOW_ENGINE_INIT_H
