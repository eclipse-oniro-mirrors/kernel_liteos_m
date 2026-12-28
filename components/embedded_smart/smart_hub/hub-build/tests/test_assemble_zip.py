"""assemble_zip.py 的测试：中枢服务的构建产物完整地进入运行时包的 hub/ 目录，其余内容不受影响。

运行（在 hub-build 目录下）：python -m unittest discover -s tests
"""
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile

SCRIPT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'generate', 'assemble_zip.py')


class AssembleZipTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = self.temp.name
        self.runtime = os.path.join(self.root, 'runtime')
        self.hub = os.path.join(self.root, 'dist')
        self.out = os.path.join(self.root, 'agent-runtime.zip')
        self.version = os.path.join(self.root, 'agent-runtime.version')
        self.write('runtime/rt/node', 'node')
        self.write('runtime/cli/opendesk', 'cli')
        self.write('runtime/node_modules/a/index.js', 'a')
        self.write('runtime/plugins/p/index.js', 'p')
        self.write('runtime/cfg/setting.json', 'model config')
        self.write('runtime/logs/x.log', 'log')
        self.write('runtime/package.json', 'top-level file')
        self.write('dist/hub.js', 'hub')
        self.write('dist/package.json', '{}')
        self.write('dist/agent-files/AGENTS.md', 'agents')
        self.write('dist/agent-files/scene-dsl/SKILL.md', 'skill')
        self.write('dist/defaults/members.json', '[]')
        self.write('dist/defaults/device/lamp.json', '{}')

    def tearDown(self):
        self.temp.cleanup()

    def write(self, rel, text):
        path = os.path.join(self.root, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', encoding='utf-8') as f:
            f.write(text)

    def run_tool(self, *extra):
        command = [sys.executable, SCRIPT, self.runtime, self.out, '--version-out', self.version, *extra]
        return subprocess.run(command, capture_output=True, text=True, encoding='utf-8', errors='replace')

    def names(self):
        with zipfile.ZipFile(self.out) as z:
            return z.namelist()

    def test_hub_files_go_together_into_hub_dir(self):
        """指定 --hub 时，hub.js、package.json、agent-files/、defaults/ 四样都在 hub/ 下，子目录保持结构"""
        result = self.run_tool('--hub', self.hub)
        self.assertEqual(result.returncode, 0, result.stderr)
        hub_entries = sorted(n for n in self.names() if n.startswith('hub/'))
        self.assertEqual(hub_entries, [
            'hub/agent-files/AGENTS.md',
            'hub/agent-files/scene-dsl/SKILL.md',
            'hub/defaults/device/lamp.json',
            'hub/defaults/members.json',
            'hub/hub.js',
            'hub/package.json',
        ])

    def test_runtime_entries_are_unchanged(self):
        """运行时原有的内容照旧打包：四个目录进入，配置、日志和顶层散文件不进入"""
        self.run_tool('--hub', self.hub)
        names = self.names()
        for expected in ('rt/node', 'cli/opendesk', 'node_modules/a/index.js', 'plugins/p/index.js'):
            self.assertIn(expected, names)
        self.assertEqual([n for n in names if n.startswith(('cfg/', 'logs/'))], [])
        self.assertNotIn('package.json', names)

    def test_config_is_optional_and_separate(self):
        """--config 只加入 cfg/setting.json，与 hub/ 无关"""
        config = os.path.join(self.root, 'setting.json')
        self.write('setting.json', 'model config')
        result = self.run_tool('--hub', self.hub, '--config', config)
        self.assertEqual(result.returncode, 0, result.stderr)
        names = self.names()
        self.assertIn('cfg/setting.json', names)
        self.assertTrue(any(n.startswith('hub/') for n in names))

    def test_version_is_sha256_of_zip(self):
        """版本标识是压缩包内容的 sha256"""
        self.run_tool('--hub', self.hub)
        with open(self.out, 'rb') as f:
            digest = hashlib.sha256(f.read()).hexdigest()
        with open(self.version, encoding='utf-8') as f:
            self.assertEqual(f.read().strip(), digest)

    def test_version_changes_when_hub_changes(self):
        """中枢服务的构建产物变了，版本标识随之变化，应用下次启动就会更新中枢服务"""
        self.run_tool('--hub', self.hub)
        with open(self.version, encoding='utf-8') as f:
            before = f.read()
        self.write('dist/hub.js', 'hub, updated')
        self.run_tool('--hub', self.hub)
        with open(self.version, encoding='utf-8') as f:
            self.assertNotEqual(f.read(), before)

        os.remove(os.path.join(self.hub, 'agent-files', 'scene-dsl', 'SKILL.md'))
        result = self.run_tool('--hub', self.hub)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_incomplete_hub_dir_is_rejected(self):
        """构建产物缺少任何一样都报错，并写明缺少的是什么"""
        shutil.rmtree(os.path.join(self.hub, 'defaults'))
        result = self.run_tool('--hub', self.hub)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('defaults', result.stderr)


if __name__ == '__main__':
    unittest.main()
