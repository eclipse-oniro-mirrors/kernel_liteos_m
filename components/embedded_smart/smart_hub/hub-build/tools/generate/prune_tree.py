"""给目标平台（linux-arm64-glibc）的 node_modules 瘦身：删除其它平台的原生包、文档、源码映射、测试目录。
用法：prune_tree.py <node_modules>"""
import os
import sys

nm = os.path.abspath(sys.argv[1])
removed = 0
removed_bytes = 0


def rm(path):
    global removed, removed_bytes
    if os.path.isfile(path) or os.path.islink(path):
        try:
            removed_bytes += os.path.getsize(path)
            os.remove(path)
            removed += 1
        except OSError:
            pass
    elif os.path.isdir(path):
        for d, _, fs in os.walk(path):
            for f in fs:
                rm(os.path.join(d, f))
        try:
            os.rmdir(path)
        except OSError:
            pass


def keep_only(subdir, keep_names, label):
    p = os.path.join(nm, subdir)
    if not os.path.isdir(p):
        print('  跳过（不存在）:', subdir)
        return
    for f in os.listdir(p):
        if f not in keep_names:
            rm(os.path.join(p, f))
    print('  %s: 仅保留 %s' % (label, ', '.join(sorted(keep_names))))


print('--- 平台原生文件')
keep_only(os.path.join('better-sqlite3', 'prebuilds'), {'linux-arm64.node'}, 'better-sqlite3')
# node-pty 没有 linux-arm64 预编译包，其余平台的二进制在板子上无法加载
keep_only(os.path.join('node-pty', 'prebuilds'), set(), 'node-pty')
keep_only(os.path.join('@earendil-works', 'pi-tui', 'native'), set(), 'pi-tui/native')

print('--- 文档 / 映射 / 测试目录')
DOC_DIRS = {'test', 'tests', '__tests__', 'test-d', 'test-d-ts', 'docs', 'doc', 'example', 'examples', 'benchmark', 'benchmarks'}
for d, dirs, files in os.walk(nm):
    pkg_root = os.path.exists(os.path.join(d, 'package.json'))
    for sub in list(dirs):
        if pkg_root and sub in DOC_DIRS:
            rm(os.path.join(d, sub))
            dirs.remove(sub)
    for f in files:
        low = f.lower()
        drop = False
        if low.endswith(('.md', '.markdown', '.map', '.ts', '.mts', '.cts')) and not low.endswith('.d.ts') and not low.endswith('.d.mts'):
            drop = not low.startswith(('license', 'licence', 'notice', 'unlicense', 'copying'))
        if drop:
            rm(os.path.join(d, f))

total = 0
count = 0
for d, _, fs in os.walk(nm):
    for f in fs:
        try:
            total += os.path.getsize(os.path.join(d, f))
            count += 1
        except OSError:
            pass
print('删除 %d 个文件，%.1fM；剩余 %d 个文件，%.1fM' % (removed, removed_bytes / 1048576, count, total / 1048576))
