"""列出 agent-runtime.zip 的内容概览：顶层结构、node_modules 顶层包、原生二进制。"""
import collections
import sys
import zipfile

path = sys.argv[1]
z = zipfile.ZipFile(path)
names = z.namelist()
size = {n: z.getinfo(n).file_size for n in names}

print('entries:', len(names))
top = collections.Counter()
for n in names:
    if size[n]:
        top[n.split('/')[0] if '/' in n else n] += size[n]
for k, v in sorted(top.items()):
    print('%8.1fM  %s' % (v / 1048576, k))

# 第三方包在压缩包顶层的 node_modules/ 下，与 cli/、plugins/ 并列
marker = 'node_modules/'
pk = collections.Counter()
for n in names:
    if n.startswith(marker) and size[n]:
        parts = n[len(marker):].split('/')
        key = '/'.join(parts[:2]) if parts[0].startswith('@') else parts[0]
        pk[key] += size[n]
print('--- node_modules 顶层包 (%d) ---' % len(pk))
for k, v in sorted(pk.items()):
    print('%8.1fM  %s' % (v / 1048576, k))

print('--- .node / 可执行 原生二进制 ---')
for n in names:
    if n.endswith('.node') or n.endswith('/node') or n.endswith('/esbuild'):
        print('%8.1fM  %s' % (size[n] / 1048576, n))

print('--- cli、cfg 下的非 node_modules 文件 ---')
for n in names:
    if n.startswith(('cli/', 'cfg/')) and size[n]:
        print('%8.1fM  %s' % (size[n] / 1048576, n))
