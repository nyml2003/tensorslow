//
// Created by venty on 2025/5/13.
//

#ifndef TENSORSLOW_ENGINE_INIT_H
#define TENSORSLOW_ENGINE_INIT_H
#include "Collections/String/BytesHelper.h"
#include "Generation/Generator.h"
#include "Lowering/Lowering.h"
#include "IR/IRHelper.h"
#include "Python3Lexer.h"
#include "Python3Parser.h"
#include "Runtime/BinaryFileParser.h"
#include "Runtime/VirtualMachine.h"
#include "Tools/Config/Config.h"
#include "Tools/Config/Schema.h"
#include "Tools/Terminal/IntermediateRepresentationTerminal.h"
#include "Tools/Terminal/Terminal.h"
#include "Tools/Terminal/VerboseTerminal.h"
#include "antlr4-runtime.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace tensorslow {
void DefineOption() {
  Schema::Accept({
    OptionConvention(
      "file",
      [](const std::string& value) {
        if (value.empty()) {
          return false;
        }
        bool file_exists = std::filesystem::exists(value);
        std::string extension =
          std::filesystem::path(value).extension().string();
        bool is_py = extension == ".py" || extension == ".pyc" ||
                      extension == ".js";
        bool is_regular = std::filesystem::is_regular_file(value);
        return file_exists && is_py && is_regular;
      },
      "", "单文件模式，指定要解析的文件"
    ),
    OptionConvention(
      "syntax",
      [](const std::string& value) {
        return value == "js" || value == "python";
      },
      "python", "前端语法：python（ANTLR）或 js（手写前端）"
    ),
    OptionConvention(
      "show_ast",
      [](const std::string& value) { return value == "true" || value.empty(); },
      "true", "是否显示抽象语法树"
    ),
    OptionConvention(
      "show_bc",
      [](const std::string& value) { return value == "true" || value.empty(); },
      "true", "是否显示生成的code object"
    ),
    OptionConvention(
      "show_tokens",
      [](const std::string& value) { return value == "true" || value.empty(); },
      "true", "是否显示词法分析结果"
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
  // 检查执行方式唯一性
  int mode_count = Config::Has("interpret") + Config::Has("compile") +
                   Config::Has("interpret_bytecode");
  if (mode_count != 1) {
    ConsoleTerminal::get_instance().error(
      "错误: 必须指定且只能指定一个执行方式：--interpret、--compile 或 "
      "--interpret_bytecode"
    );
    Schema::PrintUsage();
    exit(1);
  }

  // 检查来源唯一性
  if (!(Config::Has("file") ^ Config::Has("source"))) {
    ConsoleTerminal::get_instance().error(
      "错误: 必须指定且只能指定一个来源：--file 或 --source"
    );
    Schema::PrintUsage();
    exit(1);
  }

  // 检查 source 与 interpret_bytecode 互斥
  if (Config::Has("source") && Config::Has("interpret_bytecode")) {
    ConsoleTerminal::get_instance().error(
      "错误: 当使用 --source 时，不能启用 --interpret_bytecode 模式"
    );
    Schema::PrintUsage();
    exit(1);
  }

  // 处理文件扩展名校验
  if (Config::Has("file")) {
    std::string file_path = Config::Get("file");
    std::string ext = std::filesystem::path(file_path).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    std::string mode;
    if (Config::Has("interpret"))
      mode = "interpret";
    else if (Config::Has("interpret_bytecode"))
      mode = "interpret_bytecode";
    else
      mode = "compile";

    const bool isJs = ext == ".js" && Config::Get("syntax") == "js";
    if ((mode == "interpret" && ext != ".py" && !isJs) ||
        (mode == "interpret_bytecode" && ext != ".pyc") ||
        (mode == "compile" && ext != ".py")) {
      ConsoleTerminal::get_instance().error(
        "错误: " + mode +
        " 模式要求文件扩展名为 .py（interpret/compile）或 "
        ".pyc（interpret_bytecode），但当前文件为: " +
        ext + ""
      );
      Schema::PrintUsage();
      exit(1);
    }
  }
}

void InitRuntimeSupport() {
  Object::LoadBootstrapClasses();
  Object::LoadRuntimeSupportClasses();
  IR::RegisterIRClasses();
}

antlr4::ANTLRInputStream* CreateANTLRInputStream() {
  if (Config::Has("file")) {
    ConsoleTerminal::get_instance().info("文件名: " + Config::Get("file") + "");
    std::ifstream file(Config::Get("file"));
    return new antlr4::ANTLRInputStream(file);
  }
  if (Config::Has("source")) {
    return new antlr4::ANTLRInputStream(Config::Get("source"));
  }
  throw std::runtime_error("未指定文件或源码");
}

void DestroyANTLRInputStream(antlr4::ANTLRInputStream* input) {
  delete input;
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

// 新前端：类 JS 语法 → 词法/语法/降级 → 字节码，全程不经过 ANTLR
Object::PyCodePtr CompileJavaScript(const std::string& source,
                                    const std::string& moduleName) {
  return Lowering::CompileJavaScript(source, moduleName);
}

Object::PyCodePtr Compile(antlr4::ANTLRInputStream* inputStream) {
  Python3Lexer lexer(inputStream);
  antlr4::CommonTokenStream tokens(&lexer);
  Python3Parser parser(&tokens);

  antlr4::tree::ParseTree* tree = parser.file_input();

  //  // 打印词法
  if (Config::Has("show_tokens")) {
    for (const auto& token : tokens.getTokens()) {
      LexicalAnalysisTerminal::get_instance().info(token->toString());
    }
    ConsoleTerminal::get_instance().info("词法单元流生成完毕");
  }
  if (Config::Has("show_ast")) {
    SyntaxAnalysisTerminal::get_instance().info(tree->toStringTree(&parser));
    ConsoleTerminal::get_instance().info(
      "抽象语法树生成完毕"
    );
  }
  std::string moduleName = Config::Has("file")     ? Config::Get("file")
                           : Config::Has("source") ? "temporaryModule"
                                                   : "unreached";
  Generation::Generator visitor(tensorslow::Object::CreatePyString(moduleName));

  visitor.visit(tree);
  visitor.Visit();
  visitor.Emit();
  if (Config::Has("show_ir")) {
    visitor.Print();
    IntermediateRepresentationTerminal::get_instance().terminate();
    ConsoleTerminal::get_instance().info("中间代码树生成完毕");
  }
  auto code = visitor.Code();
  if (Config::Has("show_bc")) {
    VerboseTerminal::get_instance().switch_strategy(
      std::make_unique<ProxyTerminalStrategy>(&BytecodeTerminal::get_instance())
    );
    Object::PrintCode(code);
  }
  return code;
}

void Interpret(const tensorslow::Object::PyCodePtr& code) {
  try {
    tensorslow::Runtime::VirtualMachine::Run(code);
  } catch (const std::exception& e) {
    PrintFrame(tensorslow::Runtime::VirtualMachine::Instance().CurrentFrame());
    ConsoleTerminal::get_instance().error(e.what());
    throw;
  }
}

void HandleInterpret() {
  const std::string moduleName = Config::Has("file") ? Config::Get("file")
                                                   : "temporaryModule";
  if (Config::Get("syntax") == "js") {
    auto code = CompileJavaScript(ReadSourceText(), moduleName);
    if (Config::Has("show_bc")) {
      Object::PrintCode(code);
    }
    Interpret(code);
    return;
  }
  auto* inputStream = CreateANTLRInputStream();
  auto code = Compile(inputStream);
  DestroyANTLRInputStream(inputStream);
  Interpret(code);
}

void HandleInterpretBytecode() {
  auto filename = Config::Get("file");
  tensorslow::Runtime::BinaryFileParser parser(filename);
  auto code = parser.Parse();
  Interpret(code);
}

void HandleCompile() {
  auto* inputStream = CreateANTLRInputStream();
  auto code = Compile(inputStream);
  DestroyANTLRInputStream(inputStream);
  if (Config::Has("file")) {
    auto data = code->_serialize_()->as<tensorslow::Object::PyBytes>();
    const auto& bytes = data->Value();
    auto filePath = Config::Get("file");
    auto writePath = std::filesystem::path(filePath).replace_extension(".pyc");
    tensorslow::Collections::Write(bytes, writePath.string());
  }
}

}  // namespace tensorslow

#endif  // TENSORSLOW_ENGINE_INIT_H
