"""在大文件里按正则打印上下文。用法：ctx.py <file> <before> <after> <limit> <regex> [<regex> ...]"""
import re
import sys

path, before, after, limit = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
s = open(path, encoding='utf-8', errors='replace').read()
for pat in sys.argv[5:]:
    print('##### %s' % pat)
    hits = list(re.finditer(pat, s))
    print('（共 %d 处，显示前 %d 处）' % (len(hits), limit))
    for m in hits[:limit]:
        a = max(0, m.start() - before)
        print('>>> ' + s[a:m.start() + after].replace('\n', ' '))
        print()
