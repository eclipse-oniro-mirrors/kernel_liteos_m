"""审计一个为目标平台安装的 node_modules：列出平台变体包、.node 原生文件的 ELF 架构、体积。
用法：audit_tree.py <node_modules>"""
import os
import struct
import sys

nm = sys.argv[1]
total = 0
sizes = {}


def tree_size(p):
    s = 0
    for d, _, fs in os.walk(p):
        for f in fs:
            try:
                s += os.path.getsize(os.path.join(d, f))
            except OSError:
                pass
    return s


top = sorted(os.listdir(nm))
print('顶层条目数:', len(top))
print('--- 平台变体包 ---')
variants = []
for t in top:
    names = [t]
    if t.startswith('@'):
        names = [t + '/' + s for s in os.listdir(os.path.join(nm, t))]
    for n in names:
        if any(tag in n for tag in ('linux-', 'darwin-', 'win32-', 'android-', 'linuxmusl-', 'freebsd-')):
            variants.append(n)
for v in variants:
    sz = tree_size(os.path.join(nm, v))
    print('  %7.1fM  %s' % (sz / 1048576, v))

print('--- .node 原生文件（ELF 架构）---')
count = 0
for d, _, fs in os.walk(nm):
    for f in fs:
        if f.endswith('.node'):
            p = os.path.join(d, f)
            with open(p, 'rb') as fh:
                head = fh.read(20)
            machine = struct.unpack_from('<H', head, 18)[0] if head[:4] == b'\x7fELF' and head[5] == 1 else None
            kind = {183: 'AArch64', 62: 'x86-64', 40: 'ARM32', 3: 'x86'}.get(machine, '非ELF/其它(%s)' % machine)
            print('  %-9s %7.1fM  %s' % (kind, os.path.getsize(p) / 1048576, os.path.relpath(p, nm)))
            count += 1
print('共 %d 个 .node' % count)

print('--- 体积最大的 15 个顶层包 ---')
for t in top:
    sizes[t] = tree_size(os.path.join(nm, t))
    total += sizes[t]
for t, s in sorted(sizes.items(), key=lambda x: -x[1])[:15]:
    print('  %7.1fM  %s' % (s / 1048576, t))
print('合计: %.1fM' % (total / 1048576))
