"""build_runtime.py 的测试：从 .deb 和 Node 压缩包里挑文件、多地址下载、校验值、阶段标记、不联网的 rt 阶段，
以及 dl/opendesk 位于别的仓库里面时只动自己的仓库。

运行（在 hub-build 目录下）：python -m unittest discover -s tests
"""
import base64
import hashlib
import io
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import build_runtime


def git(*args, cwd):
    out = subprocess.run([shutil.which('git')] + list(args), cwd=cwd, capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError('git %s 失败：%s' % (' '.join(args), out.stderr))
    return out.stdout.strip()


def init_repo(path, files):
    """在 path 下建一个仓库并提交 files（{相对路径: 内容}），返回提交号"""
    os.makedirs(path, exist_ok=True)
    git('init', '-q', cwd=path)
    for name, content in files.items():
        full = os.path.join(path, name)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, 'wb') as f:
            f.write(content)
    git('add', '-A', cwd=path)
    git('-c', 'user.name=t', '-c', 'user.email=t@example.invalid', 'commit', '-q', '-m', 'init', cwd=path)
    return git('rev-parse', 'HEAD', cwd=path)


def ar_archive(members):
    """members：[(名称, 内容)]，打成 ar 归档"""
    out = io.BytesIO()
    out.write(b'!<arch>\n')
    for name, data in members:
        out.write(('%-16s%-12s%-6s%-6s%-8s%-10s`\n' % (name, '0', '0', '0', '100644', len(data))).encode('ascii'))
        out.write(data)
        if len(data) % 2:
            out.write(b'\n')
    return out.getvalue()


def tar_bytes(entries, mode):
    """entries：[(名称, 类型, 内容)]，类型为 file、link、dir；链接的内容是链接目标"""
    out = io.BytesIO()
    with tarfile.open(fileobj=out, mode=mode) as tf:
        for name, kind, data in entries:
            member = tarfile.TarInfo(name)
            if kind == 'file':
                member.size = len(data)
                member.mode = 0o755
                tf.addfile(member, io.BytesIO(data))
            elif kind == 'dir':
                member.type = tarfile.DIRTYPE
                tf.addfile(member)
            else:
                member.type = tarfile.SYMTYPE
                member.linkname = data
                tf.addfile(member)
    return out.getvalue()


def write_deb(path, data_tar):
    with open(path, 'wb') as f:
        f.write(ar_archive([('debian-binary', b'2.0\n'), ('control.tar.gz', tar_bytes([], 'w:gz')), ('data.tar.gz', data_tar)]))


def sha256(data):
    return hashlib.sha256(data).hexdigest()


LIBC_TAR = tar_bytes([
    ('./lib/aarch64-linux-gnu/', 'dir', None),
    ('./lib/aarch64-linux-gnu/libc.so.6', 'file', b'libc'),
    ('./lib/aarch64-linux-gnu/ld-linux-aarch64.so.1', 'file', b'ld'),
], 'w:gz')
STDCXX_TAR = tar_bytes([
    ('./usr/lib/aarch64-linux-gnu/', 'dir', None),
    ('./usr/lib/aarch64-linux-gnu/libstdc++.so.6.0.30', 'file', b'stdcxx'),
    ('./usr/lib/aarch64-linux-gnu/libstdc++.so.6', 'link', 'libstdc++.so.6.0.30'),
    ('./usr/lib/aarch64-linux-gnu/gconv/ISO8859-1.so', 'file', b'gconv'),
], 'w:gz')


class SelectMembersTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.deb = os.path.join(self.temp.name, 'libstdc++6.deb')
        write_deb(self.deb, STDCXX_TAR)

    def tearDown(self):
        self.temp.cleanup()

    def select(self, rules):
        with build_runtime.deb_data_tar(self.deb) as tf:
            return build_runtime.select_members(tf, rules, 'libstdc++6')

    def test_directory_rule_takes_files_directly_inside_only(self):
        # gconv/ 在下一级目录里，libstdc++.so.6 是链接：都不该带走
        picked = self.select({'usr/lib/aarch64-linux-gnu/': ''})
        self.assertEqual([(m.name, name) for m, name in picked], [('./usr/lib/aarch64-linux-gnu/libstdc++.so.6.0.30', 'libstdc++.so.6.0.30')])

    def test_file_rule_keeps_or_replaces_the_name(self):
        picked = self.select({'usr/lib/aarch64-linux-gnu/libstdc++.so.6.0.30': 'libstdc++.so.6'})
        self.assertEqual([name for _, name in picked], ['libstdc++.so.6'])

    def test_rule_matching_nothing_is_an_error(self):
        with self.assertRaises(SystemExit) as caught:
            self.select({'lib/x86_64-linux-gnu/': ''})
        self.assertIn('lib/x86_64-linux-gnu/', str(caught.exception))


class ChecksumTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.path = os.path.join(self.temp.name, 'f')
        with open(self.path, 'wb') as f:
            f.write(b'hello')

    def tearDown(self):
        self.temp.cleanup()

    def test_sha256_hex_and_npm_integrity(self):
        self.assertTrue(build_runtime.sum_matches(self.path, sha256(b'hello')))
        self.assertTrue(build_runtime.sum_matches(self.path, 'sha512-' + base64.b64encode(hashlib.sha512(b'hello').digest()).decode('ascii')))
        self.assertFalse(build_runtime.sum_matches(self.path, sha256(b'world')))


class StageRtTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        root = self.temp.name
        self.saved = {name: getattr(build_runtime, name) for name in ('DL', 'STAMPS', 'RUNTIME', 'FORCE')}
        build_runtime.DL = os.path.join(root, 'dl')
        build_runtime.STAMPS = os.path.join(root, 'dl', 'stamps')
        build_runtime.RUNTIME = os.path.join(root, 'runtime')
        build_runtime.FORCE = False
        os.makedirs(build_runtime.DL)
        files = {
            'node-v23.11.1-linux-arm64.tar.xz': tar_bytes([('node-v23.11.1-linux-arm64/bin/node', 'file', b'node')], 'w:xz'),
            'libc6_2.36_arm64.deb': ar_archive([('debian-binary', b'2.0\n'), ('data.tar.gz', LIBC_TAR)]),
            'libstdc++6_12_arm64.deb': ar_archive([('debian-binary', b'2.0\n'), ('data.tar.xz', STDCXX_TAR)]),
        }
        for name, data in files.items():
            with open(os.path.join(build_runtime.DL, name), 'wb') as f:
                f.write(data)
        self.lock = {
            'node': {'url': 'https://example.invalid/node-v23.11.1-linux-arm64.tar.xz', 'sha256': sha256(files['node-v23.11.1-linux-arm64.tar.xz'])},
            'glibc': [
                {'package': 'libc6', 'url': 'https://example.invalid/libc6_2.36_arm64.deb', 'sha256': sha256(files['libc6_2.36_arm64.deb']),
                 'extract': {'lib/aarch64-linux-gnu/': ''}},
                {'package': 'libstdc++6', 'url': 'https://example.invalid/libstdc++6_12_arm64.deb', 'sha256': sha256(files['libstdc++6_12_arm64.deb']),
                 'extract': {'usr/lib/aarch64-linux-gnu/libstdc++.so.6.0.30': 'libstdc++.so.6'}},
            ],
            'opendesk': {'source': 'git'},
        }
        self.rt = os.path.join(build_runtime.RUNTIME, 'rt')

    def tearDown(self):
        for name, value in self.saved.items():
            setattr(build_runtime, name, value)
        self.temp.cleanup()

    def read(self, name):
        with open(os.path.join(self.rt, name), 'rb') as f:
            return f.read()

    def test_node_and_renamed_libraries_land_in_rt(self):
        build_runtime.stage_rt(self.lock)
        self.assertEqual(sorted(os.listdir(self.rt)), ['ld-linux-aarch64.so.1', 'libc.so.6', 'libstdc++.so.6', 'node'])
        self.assertEqual(self.read('node'), b'node')
        self.assertEqual(self.read('libstdc++.so.6'), b'stdcxx')
        self.assertEqual(self.read('libc.so.6'), b'libc')

    def test_second_run_with_same_inputs_is_skipped(self):
        build_runtime.stage_rt(self.lock)
        os.remove(os.path.join(self.rt, 'libc.so.6'))
        build_runtime.stage_rt(self.lock)
        self.assertFalse(os.path.exists(os.path.join(self.rt, 'libc.so.6')))

    def test_missing_output_or_changed_input_triggers_rebuild(self):
        build_runtime.stage_rt(self.lock)
        os.remove(os.path.join(self.rt, 'node'))
        build_runtime.stage_rt(self.lock)
        self.assertEqual(self.read('node'), b'node')
        self.lock['node']['sha256'] = '0' * 64
        build_runtime.stage_rt(self.lock)
        self.assertEqual(self.read('libc.so.6'), b'libc')


class StampTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.saved = (build_runtime.STAMPS, build_runtime.FORCE)
        build_runtime.STAMPS = os.path.join(self.temp.name, 'stamps')
        build_runtime.FORCE = False

    def tearDown(self):
        build_runtime.STAMPS, build_runtime.FORCE = self.saved
        self.temp.cleanup()

    def test_unchanged_until_force(self):
        self.assertIsNone(build_runtime.stamp_key('rt'))
        self.assertFalse(build_runtime.unchanged('rt', 'a'))
        build_runtime.write_stamp('rt', 'a')
        self.assertTrue(build_runtime.unchanged('rt', 'a'))
        self.assertFalse(build_runtime.unchanged('rt', 'b'))
        build_runtime.FORCE = True
        self.assertFalse(build_runtime.unchanged('rt', 'a'))


class DownloadTest(unittest.TestCase):
    OFFICIAL = 'https://official.invalid/pkg.deb'
    MIRROR = 'https://mirror.invalid/pkg.deb'

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.dest = os.path.join(self.temp.name, 'dl', 'pkg.deb')
        self.saved = build_runtime.urllib.request.urlopen
        self.tried = []

    def tearDown(self):
        build_runtime.urllib.request.urlopen = self.saved
        self.temp.cleanup()

    def serve(self, by_url):
        """by_url：{地址: 返回的字节}；地址对应的值为 None 表示连不上"""
        def urlopen(request, timeout):
            self.tried.append(request.full_url)
            content = by_url[request.full_url]
            if content is None:
                raise OSError('timed out')
            return io.BytesIO(content)
        build_runtime.urllib.request.urlopen = urlopen

    def test_existing_file_with_matching_sum_is_kept(self):
        os.makedirs(os.path.dirname(self.dest))
        with open(self.dest, 'wb') as f:
            f.write(b'pkg')
        self.serve({self.OFFICIAL: b'other'})
        build_runtime.download([self.OFFICIAL], self.dest, sha256(b'pkg'))
        self.assertEqual(self.tried, [])

    def test_unreachable_address_is_retried_then_the_next_one_is_used(self):
        self.serve({self.OFFICIAL: None, self.MIRROR: b'pkg'})
        build_runtime.download([self.OFFICIAL, self.MIRROR], self.dest, sha256(b'pkg'))
        self.assertEqual(self.tried, [self.OFFICIAL] * 3 + [self.MIRROR])
        with open(self.dest, 'rb') as f:
            self.assertEqual(f.read(), b'pkg')
        self.assertFalse(os.path.exists(self.dest + '.part'))

    def test_wrong_content_from_one_address_leads_to_the_next(self):
        self.serve({self.OFFICIAL: b'evil', self.MIRROR: b'pkg'})
        build_runtime.download([self.OFFICIAL, self.MIRROR], self.dest, sha256(b'pkg'))
        self.assertEqual(self.tried, [self.OFFICIAL, self.MIRROR])

    def test_all_addresses_failing_lists_them(self):
        self.serve({self.OFFICIAL: None, self.MIRROR: None})
        with self.assertRaises(SystemExit) as caught:
            build_runtime.download([self.OFFICIAL, self.MIRROR], self.dest, sha256(b'pkg'))
        self.assertIn(self.MIRROR, str(caught.exception))
        self.assertEqual(self.tried, [self.OFFICIAL] * 3 + [self.MIRROR] * 3)
        self.assertFalse(os.path.exists(self.dest + '.part'))


class NpmGuardTest(unittest.TestCase):
    def test_refuses_a_directory_without_package_json(self):
        # cwd 下没有 package.json 时 npm 会向上层目录找，改到别的工程上
        with tempfile.TemporaryDirectory() as temp:
            with self.assertRaises(SystemExit):
                build_runtime.npm('ci', cwd=temp)


class EnsureCheckoutTest(unittest.TestCase):
    """dl/opendesk 位于别的仓库里面时，只能动它自己的仓库，外层的仓库不能受影响"""
    OUTER_ORIGIN = 'https://example.invalid/outer.git'

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = os.path.normpath(self.temp.name)
        # 外层仓库，相当于 kernel_liteos_m：记下它的提交和远端，事后用来核对没被动过
        init_repo(self.root, {'README': b'outer'})
        git('remote', 'add', 'origin', self.OUTER_ORIGIN, cwd=self.root)
        self.outer_head = git('rev-parse', 'HEAD', cwd=self.root)
        # 本地的“上游”仓库，代替网络上的远端
        self.upstream = os.path.join(self.root, 'upstream')
        self.commit = init_repo(self.upstream, {'package.json': b'{}', 'scripts/x.ts': b'x'})
        self.saved = (build_runtime.DL, build_runtime.OPENDESK_SRC)
        build_runtime.DL = os.path.join(self.root, 'dl')
        build_runtime.OPENDESK_SRC = os.path.join(self.root, 'dl', 'opendesk')
        self.src = build_runtime.OPENDESK_SRC

    def tearDown(self):
        build_runtime.DL, build_runtime.OPENDESK_SRC = self.saved
        self.temp.cleanup()

    def assert_outer_repo_untouched(self):
        self.assertEqual(git('rev-parse', 'HEAD', cwd=self.root), self.outer_head)
        self.assertEqual(git('remote', 'get-url', 'origin', cwd=self.root), self.OUTER_ORIGIN)
        self.assertNotIn('core.longpaths', git('config', '--local', '--list', cwd=self.root))
        self.assertNotIn('core.autocrlf', git('config', '--local', '--list', cwd=self.root))
        self.assertFalse(os.path.exists(os.path.join(self.root, '.git', 'shallow')))

    def test_makes_its_own_repo_inside_another_repo(self):
        build_runtime.ensure_checkout(self.upstream, self.commit)
        self.assertTrue(os.path.isdir(os.path.join(self.src, '.git')))
        self.assertEqual(git('rev-parse', 'HEAD', cwd=self.src), self.commit)
        self.assertTrue(os.path.isfile(os.path.join(self.src, 'package.json')))
        self.assert_outer_repo_untouched()

    def test_same_commit_again_neither_fetches_nor_touches_anything(self):
        build_runtime.ensure_checkout(self.upstream, self.commit)
        fetch_head = os.path.join(self.src, '.git', 'FETCH_HEAD')
        stamp = int(os.path.getmtime(fetch_head)) - 3600
        os.utime(fetch_head, (stamp, stamp))
        build_runtime.ensure_checkout(self.upstream, self.commit)
        self.assertEqual(int(os.path.getmtime(fetch_head)), stamp)
        self.assert_outer_repo_untouched()

    def test_refuses_when_the_directory_is_linked_to_another_repo(self):
        # .git 是个指针文件、指向别处的仓库时：仓库的元数据不在本目录下，必须在动配置之前停下
        os.makedirs(self.src)
        with open(os.path.join(self.src, '.git'), 'w') as f:
            f.write('gitdir: %s\n' % os.path.join(self.root, '.git').replace(os.sep, '/'))
        with self.assertRaises(SystemExit):
            build_runtime.ensure_checkout(self.upstream, self.commit)
        self.assert_outer_repo_untouched()


if __name__ == '__main__':
    unittest.main()
