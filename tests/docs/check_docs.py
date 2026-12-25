#!/usr/bin/env python3
"""Compiles every C++ example in uix's docs, and checks that the links between the pages go somewhere, that
every picture is there and is used, and that the whole examples are the ones that the pictures are drawn with.

    python3 tests/docs/check_docs.py <a build folder of the tests> [compiler]

It gets gfx's dependencies from the build folder. It gives 1 if anything's wrong."""
import glob, os, re, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
uix = os.path.normpath(os.path.join(here, '..', '..'))
docs = os.path.join(uix, 'docs')
build = sys.argv[1] if len(sys.argv) > 1 else os.path.join(uix, 'tests', 'build')
compiler = sys.argv[2] if len(sys.argv) > 2 else 'g++'
bad = 0

pages = {os.path.basename(f): open(f, encoding='utf-8').read() for f in sorted(glob.glob(docs + '/*.md'))}
anchors = {n: set(re.findall(r'<a name="([^"]+)">', s)) for n, s in pages.items()}
for name, s in pages.items():
    for link in re.findall(r'\]\(([^)]+)\)', re.sub(r'```.*?```', '', s, flags=re.S)):
        if link.startswith('http'):
            continue
        page, _, anchor = link.partition('#')
        page = page or name
        if not page.endswith('.md') or page.startswith('../'):
            ok = os.path.exists(os.path.join(docs, page))
        else:
            ok = page in pages and (not anchor or anchor in anchors[page])
        if not ok:
            print('%s: a link to nothing: %s' % (name, link))
            bad += 1

used = set(re.findall(r'\]\(images/([^)]+)\)', ''.join(pages.values())))
for file in sorted(glob.glob(docs + '/images/*')):
    if os.path.basename(file) not in used:
        print('a picture that no page has: ' + os.path.basename(file))
        bad += 1
samples = open(os.path.join(docs, 'samples', 'examples.hpp'), encoding='utf-8').read()
for code in re.findall(r'```cpp\n(class .*?)```', pages['examples.md'], re.S):
    if code not in samples:
        print('examples.md: not the same as in samples/examples.hpp: ' + code.partition('\n')[0])
        bad += 1

out, count = ['#include "doc_setup.hpp"\n'], 0
for name, s in pages.items():
    for m in re.finditer(r'```cpp\n(.*?)```', s, re.S):
        code, line = m.group(1), s.count('\n', 0, m.start()) + 2
        count += 1
        whole = '#include' in code                      # a program of its own
        types = re.search(r'^(template <|class )', code, re.M) is not None
        out.append('namespace doc%d {\n' % count)
        if whole:
            out.append('#line %d "%s"\n' % (line, name) + code)
        elif types:
            out.append('using namespace given;\n#line %d "%s"\n' % (line, name) + code)
        else:
            # (it's compiled and not run, so a loop that never ends is fine)
            out.append('[[maybe_unused]] void example(const uix::event& e) {\n(void)e;\nusing namespace given;\n#line %d "%s"\n' % (line, name) + code + '}\n')
        out.append('}\n')
out.append('int main() {}\n')
deps = glob.glob(os.path.join(build, '_deps', '*-src')) + glob.glob(os.path.join(build, '_deps', '*-src', 'src'))
include = [os.path.join(uix, 'src'), os.path.join(uix, '..', 'gfx', 'src'), here] + deps
with tempfile.TemporaryDirectory() as folder:
    file = os.path.join(folder, 'docs.cpp')
    open(file, 'w', encoding='utf-8').write(''.join(out))
    r = subprocess.run([compiler, '-std=c++17', '-Wall', '-Wextra', '-Wno-unused', '-Wno-unused-parameter', '-fsyntax-only'] + ['-I' + i for i in include] + [file], capture_output=True, text=True)
    if r.returncode != 0 or r.stderr:
        print(r.stderr)
        bad += 1
print('%d pages, %d examples, %s' % (len(pages), count, 'all good' if bad == 0 else 'not right'))
sys.exit(1 if bad else 0)
