"""在 bundle 中查找与 node_modules 顶层包名相同的字符串字面量（即可能被加载的包），
以及 wasm 资源、createRequire 包装函数的定义。用法：bundle_candidates.py <bundle> <node_modules>"""
import os
import re
import sys

s = open(sys.argv[1], encoding='utf-8', errors='replace').read()
nm = sys.argv[2]
names = set(os.listdir(nm))
for scope in [n for n in names if n.startswith('@')]:
    for sub in os.listdir(os.path.join(nm, scope)):
        names.add(scope + '/' + sub)
names = {n for n in names if not n.startswith('.')}

print('--- 与包名相同的字符串字面量 ---')
for n in sorted(names, key=len, reverse=True):
    pat = re.compile(r'(["\'`])' + re.escape(n) + r'(["\'`/])')
    hits = list(pat.finditer(s))
    if not hits:
        continue
    ctx = []
    for m in hits[:2]:
        a = max(0, m.start() - 70)
        ctx.append(s[a:m.end() + 50].replace('\n', ' '))
    print('%s  x%d' % (n, len(hits)))
    for c in ctx:
        print('      ' + c)

print('--- .wasm 资源引用 ---')
for m in sorted(set(re.findall(r'["\'][^"\'\n]{0,80}\.wasm[^"\'\n]{0,20}["\']', s)))[:30]:
    print('  ' + m)

print('--- createRequire 包装函数定义 ---')
for m in re.finditer(r'function ([A-Za-z_$][\w$]*)\(([A-Za-z_$][\w$]*)\)\{[^}]{0,120}__createRequire\([^)]*\)[^}]{0,160}\}', s):
    print('  ' + m.group(0)[:300])
    h = m.group(1)
    specs = sorted(set(re.findall(r'\b' + re.escape(h) + r'\((["\'])([^"\']+)\1\)', s)))
    print('    经其加载:', [x[1] for x in specs])
for m in re.finditer(r'([A-Za-z_$][\w$]*)\s*=\s*__createRequire\([^)]*\)', s):
    h = m.group(1)
    specs = sorted(set(re.findall(r'\b' + re.escape(h) + r'\((["\'])([^"\']+)\1\)', s)))
    print('  %s = createRequire(...); 经其加载: %s' % (h, [x[1] for x in specs]))
