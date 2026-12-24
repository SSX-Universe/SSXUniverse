#!/usr/bin/env python3
"""Turn the splat-based SSX Tricky matching decomp into a plain C++ source tree.

The matching decomp keeps every function twice: an INCLUDE_ASM stub that links the retail
assembly, and the decompiled C++ under `#ifdef SKIP_ASM`. This script keeps only the C++:

  * `#ifdef SKIP_ASM` blocks are kept (their #ifdef/#else/#endif lines removed),
  * `#ifndef SKIP_ASM` blocks are kept too, with both branches of an #else: upstream uses them only for data
    definitions (string literals and variables of functions still linked from asm, which decompiled code
    refers to by their D_ names too), and the data must stay defined,
  * INCLUDE_ASM / INCLUDE_ASM_FILE / INCLUDE_RODATA lines are dropped,
  * every other preprocessor line is passed through untouched.

It is meant to be run once to create game/, after which game/ is the source of truth for the
port. It can be re-run into a scratch folder to diff against newer decomp commits.

usage: convert_decomp.py <decomp checkout> <output dir>

Ported from SSX3AR's tools/convert_decomp.py (GlitcherOG). In SSX Universe the output is never edited by hand
or committed: tools/tricky/prepare.py converts the pinned upstream commit into the build folder and applies
games/tricky/decomp/port.patch on top.
"""
import os
import re
import shutil
import sys

STUB_RE = re.compile(r'^\s*(INCLUDE_ASM|INCLUDE_ASM_FILE|INCLUDE_RODATA)\s*\(.*\)\s*;?\s*$')
IF_RE = re.compile(r'^\s*#\s*(if|ifdef|ifndef)\b(.*)$')
ELSE_RE = re.compile(r'^\s*#\s*else\b')
ELIF_RE = re.compile(r'^\s*#\s*elif\b')
ENDIF_RE = re.compile(r'^\s*#\s*endif\b')

SOURCE_EXTS = ('.c', '.cpp', '.h', '.hpp', '.inc')


def classify(kind, rest):
    """True for `#ifdef SKIP_ASM`, 'data' for `#ifndef SKIP_ASM` (a data block, kept whole), None otherwise."""
    rest = rest.split('//')[0].split('/*')[0].strip()
    if kind == 'ifdef' and rest == 'SKIP_ASM':
        return True
    if kind == 'ifndef' and rest == 'SKIP_ASM':
        return 'data'
    if kind == 'if' and rest in ('defined(SKIP_ASM)', 'defined SKIP_ASM'):
        return True
    if kind == 'if' and rest in ('!defined(SKIP_ASM)', '!defined SKIP_ASM'):
        return 'data'
    return None


def convert_text(text, path):
    out = []
    # Stack entries: ('pass',) for conditionals we don't evaluate, or ('eval', active_now).
    stack = []

    def emitting():
        return all(e[1] for e in stack if e[0] == 'eval')

    for lineno, line in enumerate(text.splitlines(keepends=True), 1):
        m = IF_RE.match(line)
        if m:
            value = classify(m.group(1), m.group(2))
            if value is None:
                stack.append(('pass', True))
                if emitting():
                    out.append(line)
            elif value == 'data':
                stack.append(('data', True))
            else:
                stack.append(('eval', value))
            continue
        if ELIF_RE.match(line):
            if stack and stack[-1][0] in ('eval', 'data'):
                raise SystemExit(f'{path}:{lineno}: #elif on SKIP_ASM is not handled')
            if emitting():
                out.append(line)
            continue
        if ELSE_RE.match(line):
            if stack and stack[-1][0] == 'eval':
                stack[-1] = ('eval', not stack[-1][1])
            elif stack and stack[-1][0] == 'data':
                pass  # both branches of a data block are kept
            elif emitting():
                out.append(line)
            continue
        if ENDIF_RE.match(line):
            if not stack:
                raise SystemExit(f'{path}:{lineno}: unbalanced #endif')
            top = stack.pop()
            if top[0] == 'pass' and emitting():
                out.append(line)
            continue
        if not emitting():
            continue
        if STUB_RE.match(line):
            continue
        out.append(line)
    if stack:
        raise SystemExit(f'{path}: unterminated conditional')

    # Collapse the blank-line runs the removed stubs leave behind.
    result = re.sub(r'\n{3,}', '\n\n', ''.join(out))
    return result


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1
    src_root, dst_root = sys.argv[1], sys.argv[2]
    count = 0
    for sub in ('src', 'include'):
        for dirpath, _, files in os.walk(os.path.join(src_root, sub)):
            rel = os.path.relpath(dirpath, src_root)
            for name in files:
                src = os.path.join(dirpath, name)
                dst = os.path.join(dst_root, rel, name)
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                if name.endswith(SOURCE_EXTS):
                    with open(src, encoding='utf-8', errors='surrogateescape', newline='') as f:
                        text = f.read()
                    with open(dst, 'w', encoding='utf-8', errors='surrogateescape', newline='') as f:
                        f.write(convert_text(text, src))
                    count += 1
                elif name.lower() not in ('macro.inc',):
                    shutil.copyfile(src, dst)
    print(f'converted {count} files into {dst_root}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
