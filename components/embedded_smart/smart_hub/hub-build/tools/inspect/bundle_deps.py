"""从 esbuild 产出的 ESM bundle 里提取运行时真正需要外部安装的包（裸模块名），
并打印引擎选择相关代码片段。用法：bundle_deps.py <bundle-path>"""
import re
import sys

s = open(sys.argv[1], encoding='utf-8', errors='replace').read()

bare = set()
node_builtin = set()
for m in re.finditer(r'\bfrom\s*["\']([^"\']+)["\']', s):
    spec = m.group(1)
    if spec.startswith(('.', '/', 'node:', 'data:', 'http')):
        if spec.startswith('node:'):
            node_builtin.add(spec)
        continue
    bare.add(spec)
for m in re.finditer(r'\bimport\s*\(\s*["\']([^"\']+)["\']\s*\)', s):
    spec = m.group(1)
    if not spec.startswith(('.', '/', 'node:')):
        bare.add(spec)

print('--- 静态 import / 字面量 dynamic import 的裸模块 (%d) ---' % len(bare))
for b in sorted(bare):
    print('  ' + b)

# createRequire 包装后的 require 助手：形如 function y_o(t){return __createRequire(t)} 再被 y_o("x") 调用。
helpers = set()
for m in re.finditer(r'function\s+([A-Za-z_$][\w$]*)\s*\(\s*([\w$]+)\s*\)\s*\{\s*return\s+__createRequire\s*\(\s*\2\s*\)', s):
    helpers.add(m.group(1))
if not helpers:
    for m in re.finditer(r'([A-Za-z_$][\w$]*)\s*=\s*__createRequire\b', s):
        helpers.add(m.group(1))
print('--- createRequire 助手:', sorted(helpers))
req = set()
for h in helpers:
    for m in re.finditer(r'\b' + re.escape(h) + r'\s*\(\s*["\']([^"\']+)["\']\s*\)', s):
        spec = m.group(1)
        if not spec.startswith(('.', '/', 'node:')):
            req.add(spec)
print('--- 经 createRequire 加载的裸模块 (%d) ---' % len(req))
for b in sorted(req):
    print('  ' + b)

print('--- 引擎/存储相关的环境变量名 ---')
for m in sorted(set(re.findall(r'"(OPENDESK_[A-Z0-9_]*(?:ENGINE|PROFILE|STORE|STORAGE|WASM|SQLITE|VECTOR|SEARCH|INDEX|TOKENIZER|BM25)[A-Z0-9_]*)"', s))):
    print('  ' + m)

print('--- j0i() / kmr[ 使用处 ---')
for pat in (r'j0i\(\)', r'kmr\[', r'z0i\('):
    for m in list(re.finditer(pat, s))[:6]:
        a = max(0, m.start() - 260)
        print('  [%s] ...%s' % (pat, s[a:m.start() + 360].replace('\n', ' ')))
        print()
