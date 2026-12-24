#!/usr/bin/env python3
"""Turn the splat-based SSX Tricky matching decomp into a plain C++ source tree.

The matching decomp keeps every function twice: an INCLUDE_ASM stub that links the retail
assembly, and the decompiled C++ under `#ifdef SKIP_ASM`. This script keeps only the C++:

  * `#ifdef SKIP_ASM` blocks are kept (their #ifdef/#else/#endif lines removed),
  * `#ifndef SKIP_ASM` blocks are dropped (their #else branch kept): the decomp's C++ form of every file is the one
    with SKIP_ASM defined (its maintainers' rule; SSX 3's converter kept them, as its decomp needed),
  * INCLUDE_ASM / INCLUDE_ASM_FILE / INCLUDE_RODATA lines are dropped,
  * `long` becomes `long long`, and an integer literal's L suffix LL: the EE's long is 64 bits, as the decomp's code
    expects (packets, doubleword copies, 1UL << 60), and on Windows it would be 32,
  * `reinterpret_cast<T>` becomes `ps2_ptr_cast<T>` (games/tricky/port/include/ps2/compat.h), except to a reference:
    between two pointers that is the same cast, and between a pointer and an integer it goes through the port's
    32-bit references (ps2/ptr32.h), as an address no longer fits an int,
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
    """True for `#ifdef SKIP_ASM`, False for `#ifndef SKIP_ASM`, None otherwise."""
    rest = rest.split('//')[0].split('/*')[0].strip()
    if kind == 'ifdef' and rest == 'SKIP_ASM':
        return True
    if kind == 'ifndef' and rest == 'SKIP_ASM':
        return False
    if kind == 'if' and rest in ('defined(SKIP_ASM)', 'defined SKIP_ASM'):
        return True
    if kind == 'if' and rest in ('!defined(SKIP_ASM)', '!defined SKIP_ASM'):
        return False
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
            else:
                stack.append(('eval', value))
            continue
        if ELIF_RE.match(line):
            if stack and stack[-1][0] == 'eval':
                raise SystemExit(f'{path}:{lineno}: #elif on SKIP_ASM is not handled')
            if emitting():
                out.append(line)
            continue
        if ELSE_RE.match(line):
            if stack and stack[-1][0] == 'eval':
                stack[-1] = ('eval', not stack[-1][1])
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
    return ptr_casts(widen_long(result))


LONG_RE = re.compile(r'(?<![\w])long(?![\w])')
CODE_RE = re.compile(r'(//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\')', re.S)


def widen_long(text):
    """`long` as the EE has it, 64 bits: a lone `long` (not already `long long`, not `long double`) becomes
    `long long`. Comments and literals are left alone."""
    def code(part):
        part = re.sub(r'(?<![\w])long(?![\w])(?!\s+(?:long|double)\b)', lambda m: 'long long', part)
        # and integer literals with an L suffix (1UL << 60 is 0 where long is 32 bits): L becomes LL
        return re.sub(r'(?<![\w.])(0[xX][0-9A-Fa-f]+|[0-9]+)([uU]?)[lL]([uU]?)(?![\w])', r'\1\2LL\3', part)
    pieces = CODE_RE.split(text)
    for i in range(0, len(pieces), 2):
        piece = pieces[i]
        # leave `long long` as it is: mark it, widen the rest, put it back
        piece = re.sub(r'\blong\s+long\b', '\x00LL\x00', piece)
        piece = code(piece)
        pieces[i] = piece.replace('\x00LL\x00', 'long long')
    return ''.join(pieces)


def ptr_casts(text):
    """`reinterpret_cast<T>` to `ps2_ptr_cast<T>` in code, unless T is a reference. Comments and literals are left
    alone."""
    def code(part):
        out = []
        i = 0
        while True:
            j = part.find('reinterpret_cast<', i)
            if j < 0:
                out.append(part[i:])
                return ''.join(out)
            if j > 0 and (part[j - 1].isalnum() or part[j - 1] == '_'):
                out.append(part[i:j + 1])
                i = j + 1
                continue
            k = j + len('reinterpret_cast<')
            depth = 1
            while k < len(part) and depth:
                depth += {'<': 1, '>': -1}.get(part[k], 0)
                k += 1
            target = part[j + len('reinterpret_cast<'):k - 1]
            out.append(part[i:j])
            out.append(('reinterpret_cast<' if target.rstrip().endswith('&') else 'ps2_ptr_cast<') + target + '>')
            i = k
    pieces = CODE_RE.split(text)
    for i in range(0, len(pieces), 2):
        pieces[i] = code(pieces[i])
    return ''.join(pieces)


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
