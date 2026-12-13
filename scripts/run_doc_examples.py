#!/usr/bin/env python3
"""run_doc_examples.py - compile and run complete programs from the docs.

Each entry names a markdown file, the heading of the section holding the
program, and lines its output must contain. The first fenced code block
under that heading is extracted, built against src/ with $CXX (default
c++), run, and its output checked. The same program in the HTML mirror
(pages/guide/*.html) must match the markdown character for character.

Added after a review of 2.1.0 found the 2D examples printing x=7 y=7
where the guide said (107, 57).

Usage: scripts/run_doc_examples.py <build_dir>
Exit status 0 when every example builds, runs and prints what it should.
"""
import html
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

EXAMPLES = [
    ('docs/getting-started.md', '## Using the 2D transform module',
     ['x=107 y=57']),
    ('docs/examples.md', '## 8.',
     ['transformed = (108.660, 55.000)', 'as integers = (108, 54)',
      'inverse of (100, 50) = (-0.001, -0.001)']),
]


def read(path):
    with open(os.path.join(ROOT, path), encoding='utf-8') as f:
        return f.read().replace('\r\n', '\n')


def md_block(text, heading):
    start = text.find('\n' + heading)
    if start < 0:
        return None
    m = re.search(r'```[a-z+]*\n(.*?)```', text[start:], re.S)
    return m.group(1) if m else None


def html_has(text, code):
    blocks = re.findall(r'<pre><code[^>]*>(.*?)</code></pre>', text, re.S)
    return any(html.unescape(b).strip('\n') == code.strip('\n') for b in blocks)


def main():
    build = sys.argv[1] if len(sys.argv) > 1 else 'build'
    cxx = os.environ.get('CXX', 'c++').split()
    failed = 0
    for i, (path, heading, expect) in enumerate(EXAMPLES):
        code = md_block(read(path), heading)
        if code is None:
            print(f'  FAIL {path}: no code block under "{heading}"')
            failed += 1
            continue
        mirror = 'pages/guide/' + os.path.basename(path)[:-3] + '.html'
        if not html_has(read(mirror), code):
            print(f'  FAIL {mirror}: example differs from {path} "{heading}"')
            failed += 1
        src = os.path.join(build, f'doc_example_{i}.cpp')
        exe = os.path.join(build, f'doc_example_{i}')
        with open(src, 'w') as f:
            f.write(code)
        cmd = cxx + ['-x', 'c++', '-I' + os.path.join(ROOT, 'src'), src,
                     os.path.join(ROOT, 'src/FR_math.c'),
                     os.path.join(ROOT, 'src/FR_math_2D.cpp'), '-o', exe]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            print(f'  FAIL {path} "{heading}": does not build\n{r.stderr}')
            failed += 1
            continue
        out = subprocess.run([exe], capture_output=True, text=True).stdout
        missing = [e for e in expect if e not in out]
        if missing:
            print(f'  FAIL {path} "{heading}": expected {missing}, got:\n{out}')
            failed += 1
        else:
            print(f'  {path} "{heading}": PASS')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
