"""解包 .deb（ar 归档）里的 data.tar.*，用法：deb_extract.py <deb> <输出目录> [成员路径前缀...]"""
import io
import lzma
import os
import sys
import tarfile

deb, out = sys.argv[1], sys.argv[2]
prefixes = tuple(sys.argv[3:])


def read_ar(path):
    with open(path, 'rb') as f:
        magic = f.read(8)
        if magic != b'!<arch>\n':
            raise SystemExit('不是 ar 归档: %r' % magic)
        while True:
            hdr = f.read(60)
            if len(hdr) < 60:
                break
            name = hdr[:16].decode('ascii').strip().rstrip('/')
            size = int(hdr[48:58].decode('ascii').strip())
            yield name, f.read(size)
            if size % 2:
                f.read(1)


for name, data in read_ar(deb):
    if not name.startswith('data.tar'):
        continue
    with tarfile.open(fileobj=io.BytesIO(data), mode='r:*') as tf:
        for m in tf:
            if not m.isfile():
                continue
            if prefixes and not any(m.name.lstrip('./').startswith(p) for p in prefixes):
                continue
            dest = os.path.join(out, os.path.basename(m.name))
            os.makedirs(out, exist_ok=True)
            with open(dest, 'wb') as o:
                o.write(tf.extractfile(m).read())
            os.chmod(dest, 0o755)
            print('解出: %s (%d 字节)' % (dest, m.size))
