# -*- coding: utf-8 -*-
"""把旧 Python 语法的用例机械翻译成类 JS 语法（一次性语料迁移工具）。

只覆盖本项目语料实际用到的语法：
  def/class/if/elif/else/for/while/return/pass、range 循环、
  以及 and/or/not/is/None/True/False 这类字面替换。
复杂特性（推导式、lambda、try/except）遇到时直接放弃，避免"翻译出错的代码"。
"""
import io
import re
import sys
import tokenize

KEYWORD_MAP = {
    "None": "null",
    "True": "true",
    "False": "false",
    "and": "&&",
    "or": "||",
    "not": "!",
}


def logical_statements(source):
    """把源码切成逻辑行：括号内的换行算同一条语句。"""
    result = []
    current = []
    indent = 0
    for tok in tokenize.generate_tokens(io.StringIO(source).readline):
        if tok.type in (
            tokenize.INDENT, tokenize.DEDENT, tokenize.NL,
            tokenize.COMMENT, tokenize.ENCODING, tokenize.ENDMARKER,
        ):
            continue
        if tok.type == tokenize.NEWLINE:
            if current:
                result.append((indent, current))
            current = []
            continue
        if not current:
            indent = tok.start[1]
        current.append(tok)
    return result


def render(tokens, lines):
    """按原始间隔拼回文本，并做关键字替换（只动 NAME 记号，不碰字符串）。"""
    out = []
    prev = None
    index = 0
    while index < len(tokens):
        tok = tokens[index]
        gap = ""
        if prev is not None:
            if tok.start[0] == prev.end[0]:
                gap = lines[tok.start[0] - 1][prev.end[1]:tok.start[1]]
            else:
                gap = " "
        name = tok.string
        if tok.type == tokenize.NAME:
            if name == "is":
                nxt = tokens[index + 1] if index + 1 < len(tokens) else None
                if nxt is not None and nxt.type == tokenize.NAME and nxt.string == "not":
                    name = "!=="
                    index += 1
                else:
                    name = "==="
            elif name in KEYWORD_MAP:
                name = KEYWORD_MAP[name]
        out.append(gap + name)
        prev = tokens[index]
        index += 1
    return re.sub(r"\s+", " ", "".join(out)).strip()


def translate(source):
    lines = source.splitlines()
    out = []
    stack = []  # (indent, kind)

    def emit(line):
        out.append("  " * len(stack) + line)

    def close_blocks(indent, keep_top_open=False):
        while stack and indent <= stack[-1][0]:
            if keep_top_open and indent == stack[-1][0]:
                stack.pop()
                return
            stack.pop()
            emit("}")

    for indent, tokens in logical_statements(source):
        text = render(tokens, lines)
        chained = text.startswith("elif ") or text == "else:"
        close_blocks(indent, keep_top_open=chained)

        if text.startswith("def "):
            match = re.match(r"def (\w+)\((.*)\):$", text)
            if match is None:
                raise SystemExit(f"无法翻译: {text}")
            name, params = match.group(1), match.group(2)
            inside_class = bool(stack) and stack[-1][1] == "class"
            emit(f"{name}({params}) {{" if inside_class
                 else f"function {name}({params}) {{")
            stack.append((indent, "def"))
            continue

        if text.startswith("class "):
            match = re.match(r"class (\w+)(?:\((.*)\))?:$", text)
            if match is None:
                raise SystemExit(f"无法翻译: {text}")
            name, base = match.group(1), match.group(2)
            emit(f"class {name} extends {base} {{" if base else f"class {name} {{")
            stack.append((indent, "class"))
            continue

        if text.startswith("for "):
            match = re.match(r"for (\w+) in range\((.*)\):$", text)
            if match is not None:
                var = match.group(1)
                args = [part.strip() for part in match.group(2).split(",")]
                if len(args) == 1:
                    start, end, step = "0", args[0], "1"
                elif len(args) == 2:
                    start, end, step = args[0], args[1], "1"
                else:
                    start, end, step = args
                if step == "1":
                    emit(f"for (let {var} = {start}; {var} < {end}; {var} += 1) {{")
                else:
                    compare = ">" if step.startswith("-") else "<"
                    emit(
                        f"for (let {var} = {start}; {var} {compare} {end}; {var} += {step}) {{"
                    )
                stack.append((indent, "for"))
                continue
            match = re.match(r"for (\w+) in (.*):$", text)
            if match is None:
                raise SystemExit(f"无法翻译: {text}")
            emit(f"for (const {match.group(1)} of {match.group(2)}) {{")
            stack.append((indent, "for"))
            continue

        if text.startswith("while "):
            cond = text[len("while "):-1].strip()
            emit(f"while ({cond}) {{")
            stack.append((indent, "while"))
            continue

        if text.startswith("if "):
            cond = text[len("if "):-1].strip()
            emit(f"if ({cond}) {{")
            stack.append((indent, "if"))
            continue

        if text.startswith("elif "):
            cond = text[len("elif "):-1].strip()
            emit(f"}} else if ({cond}) {{")
            stack.append((indent, "if"))
            continue

        if text == "else:":
            emit("} else {")
            stack.append((indent, "else"))
            continue

        if text == "pass":
            continue

        if text.startswith("return"):
            rest = text[len("return"):].strip()
            emit(f"return {rest};" if rest else "return;")
            continue

        emit(text + ";")

    while stack:
        stack.pop()
        emit("}")

    return "\n".join(out) + "\n"


def main():
    if len(sys.argv) < 2:
        print("用法: py2js.py <input.py> [output.js]")
        return 1
    source = open(sys.argv[1], encoding="utf-8").read()
    result = translate(source)
    if len(sys.argv) > 2:
        open(sys.argv[2], "w", encoding="utf-8").write(result)
        print(f"已写入 {sys.argv[2]}")
    else:
        print(result)
    return 0


if __name__ == "__main__":
    sys.exit(main())
