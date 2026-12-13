#!/usr/bin/env python3
"""check_doc_signatures.py - check the docs against the headers.

Every FR_ / fr_ name the docs use with an argument list must exist in
src/FR_math.h, src/FR_math_2D.h or src/FR_defs.h (as a function or a
function-like macro), and be called with the number of arguments the
header declares. Documented prototypes such as `s32 fr_mul(s32 x, s32 y,
u16 radix)` must match the header's parameter types.

This catches the kind of drift reported in issue #23, where the primer
showed FR_FixMuls(a, b, r) for a function that took two arguments.

Names removed from the API (the 2.0.x FR_Fix* helpers) are accepted only
in migration text: called with their old argument count, on a line that
says they were removed or within the six lines after one that does
("removed", "Migrating", "2.0.x"). Anywhere else, FR_FixMuls(a, b, r) or
even FR_FixMuls(a, b) is reported. Release history (docs/releases.md) is
not checked.

Usage: scripts/check_doc_signatures.py [files...]
Exit status 0 when everything matches, 1 otherwise.
"""
import html
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HEADERS = ['src/FR_defs.h', 'src/FR_math.h', 'src/FR_math_2D.h']
OPTION_SOURCES = ['src/FR_math.c']   # build options tested with #ifdef
DOCS = (['README.md', 'llms.txt', 'agents.md'] +
        sorted('docs/' + f for f in os.listdir(os.path.join(ROOT, 'docs')) if f.endswith('.md')) +
        sorted('pages/guide/' + f for f in os.listdir(os.path.join(ROOT, 'pages/guide')) if f.endswith('.html')) +
        ['pages/index.html'])
# removed names and their old argument counts; accepted only in migration text
REMOVED = {'FR_FixMuls': 2, 'FR_FixMulSat': 2, 'FR_FixAddSat': 2, 'FR_hypot_fast': 2,
           'FR_FIXMUL_S16': 2, 'FR_FIXMULSAT_S16': 2, 'FR_atan2_32': 2}
MIGRATION = re.compile(r'[Rr]emoved|Migrat|2\.0\.x')
MIGRATION_LINES = 6
SKIP_DOCS = {'docs/releases.md'}
TYPES = r'(?:s8|s16|s32|s64|u8|u16|u32|u64|void|int|bool|char|const\s+char\s*\*)'


def strip_comments(s):
    s = re.sub(r'/\*.*?\*/', ' ', s, flags=re.S)
    return re.sub(r'//[^\n]*', ' ', s)


def split_args(text, start):
    """text[start] == '('. Return (list of top-level args, end index) or None."""
    depth, args, cur, i = 0, [], '', start
    while i < len(text):
        c = text[i]
        if c == '(':
            depth += 1
            if depth > 1:
                cur += c
        elif c == ')':
            depth -= 1
            if depth == 0:
                args.append(cur.strip())
                return [a for a in args if a != ''] if args != [''] else [], i
            cur += c
        elif c == ',' and depth == 1:
            args.append(cur.strip())
            cur = ''
        elif c == '\n' and depth == 1 and text[i + 1:i + 2] == '\n':
            return None, i      # ran into a blank line: not a call
        else:
            cur += c
        i += 1
    return None, i


def header_api():
    api = {}     # name -> (kind, nargs or set of nargs, [param types])
    for h in HEADERS:
        src = strip_comments(open(os.path.join(ROOT, h)).read().replace('\r\n', '\n'))
        src = re.sub(r'\\\n', ' ', src)
        for m in re.finditer(r'#\s*define\s+(\w+)\(([^)]*)\)', src):
            n = len([a for a in m.group(2).split(',') if a.strip()])
            api.setdefault(m.group(1), ('macro', set(), None))[1].add(n)
        for m in re.finditer(r'#\s*define\s+(\w+)\b(?!\()', src):
            api.setdefault(m.group(1), ('object', set(), None))
        for m in re.finditer(r'\b(?:defined\s*\(?|ifn?def\s+)\s*(\w+)', src):
            api.setdefault(m.group(1), ('object', set(), None))
        for m in re.finditer(r'\b(?:struct|class)\s+(\w+)', src):
            api.setdefault(m.group(1), ('object', set(), None))
        for m in re.finditer(r'(?:^|[;{}\n])\s*(?:static\s+inline\s+|inline\s+|extern\s+)?'
                             r'(?:const\s+)?(\w+)\s*\*?\s+\*?(\w+)\s*\(', src):
            name = m.group(2)
            if m.group(1) in ('return', 'define', 'if', 'while', 'else'):
                continue
            args, _ = split_args(src, m.end() - 1)
            if args is None:
                continue
            if args == ['void']:
                args = []
            defaults = sum(1 for a in args if '=' in a)
            types = [re.sub(r'\s*=.*', '', a) for a in args]
            types = [re.sub(r'\s+\**\w+$', '', t).replace(' ', '') if re.search(r'\w\s+\**\w+$', t) else t.replace(' ', '')
                     for t in types]
            ent = api.setdefault(name, ('func', set(), types))
            for k in range(len(args) - defaults, len(args) + 1):
                ent[1].add(k)
    for f in OPTION_SOURCES:
        src = open(os.path.join(ROOT, f)).read()
        for m in re.finditer(r'\b(?:defined\s*\(?|ifn?def\s+)\s*(\w+)', src):
            api.setdefault(m.group(1), ('object', set(), None))
    return api


def doc_code(path):
    """The code in a doc (fenced blocks and inline code in Markdown, <pre>
    and <code> in HTML), with everything else blanked out so line numbers
    still match. llms.txt and other plain-text files are all code."""
    s = open(os.path.join(ROOT, path)).read().replace('\r\n', '\n')
    keep = [False] * len(s)
    if path.endswith('.md') or path.endswith('.txt'):
        for m in re.finditer(r'^```.*?^```', s, re.S | re.M):
            keep[m.start():m.end()] = [True] * (m.end() - m.start())
        for m in re.finditer(r'(?<!`)`([^`\n]+)`(?!`)', s):
            keep[m.start(1):m.end(1)] = [True] * (m.end(1) - m.start(1))
    elif path.endswith('.html'):
        for m in re.finditer(r'<(pre|code)\b[^>]*>(.*?)</\1>', s, re.S):
            keep[m.start(2):m.end(2)] = [True] * (m.end(2) - m.start(2))
    else:
        keep = [True] * len(s)
    out = ''.join(c if k or c == '\n' else ' ' for c, k in zip(s, keep))
    if path.endswith('.html'):
        out = re.sub(r'<[^>]+>', lambda m: ' ' * len(m.group(0)), out)
        out = html.unescape(out)
    # string literals (printf formats) are not calls
    out = re.sub(r'"(?:[^"\\\n]|\\.)*"', lambda m: '"' + ' ' * (len(m.group(0)) - 2) + '"', out)
    return out


def main(argv):
    api = header_api()
    files = argv[1:] or [d for d in DOCS if d not in SKIP_DOCS]
    problems = 0
    for path in files:
        text = doc_code(path)
        raw = open(os.path.join(ROOT, path)).read().replace('\r\n', '\n').split('\n')
        # names the doc defines itself (example helpers) and placeholders
        local = set(re.findall(r'\b' + TYPES + r'\s+\**((?:FR|fr)_\w+)\s*\([^)]*\)\s*\{', text))
        local |= set(re.findall(r'\b((?:FR|fr)_[xX]+)\b', text))
        for m in re.finditer(r'\b((?:FR|fr)_\w+)\s*\(', text):
            name = m.group(1)
            line = text.count('\n', 0, m.start()) + 1
            if name in local:
                continue
            if name in REMOVED:
                args, _ = split_args(text, m.end() - 1)
                near = '\n'.join(raw[max(0, line - 1 - MIGRATION_LINES):line])
                if not MIGRATION.search(near):
                    print('%s:%d: %s was removed; it may appear only in migration text' %
                          (path, line, name))
                    problems += 1
                elif args is not None and len(args) != REMOVED[name]:
                    print('%s:%d: %s called with %d argument(s); it took %d' %
                          (path, line, name, len(args), REMOVED[name]))
                    problems += 1
                continue
            if name not in api:
                print('%s:%d: %s is not declared in the headers' % (path, line, name))
                problems += 1
                continue
            kind, nargs, types = api[name]
            if kind == 'object':
                continue
            args, _ = split_args(text, m.end() - 1)
            if args is None:
                continue
            # a documented prototype: compare parameter types
            pre = text[max(0, m.start() - 24):m.start()]
            if types is not None and re.search(TYPES + r'\s*\*?\s*$', pre) and args and \
                    all(re.match(TYPES + r'\s*\**\s*\w+(\s*=.*)?$', a) for a in args):
                got = [re.sub(r'\s*=.*', '', a) for a in args]
                got = [re.sub(r'\s+\**\w+$', '', g).replace(' ', '') for g in got]
                if got != types[:len(got)] or len(got) not in nargs:
                    print('%s:%d: %s(%s) does not match the header: (%s)' %
                          (path, line, name, ', '.join(got), ', '.join(types)))
                    problems += 1
                continue
            if args == ['...'] or any(a in ('...', '…') for a in args):
                continue
            if len(args) not in nargs:
                print('%s:%d: %s called with %d argument(s); the header takes %s' %
                      (path, line, name, len(args), ' or '.join(str(n) for n in sorted(nargs))))
                problems += 1
    if problems:
        print('%d problem(s)' % problems)
        return 1
    print('Docs match the headers (%d files).' % len(files))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
