"""一键生成 Agent 运行时（runtime/）和应用安装包里的 agent-runtime.zip。

运行时由四部分组成，来源各不相同，这个脚本把它们一次备齐：

    rt/                                  Node（官方 linux-arm64 包）和 glibc（Debian bookworm 的 .deb），下载后解出
    cli/opendesk、plugins/、插件 SDK      上游 OpenDesk 的命令行程序、内置插件和插件 SDK
    node_modules/ 其余部分               OpenDesk 运行时加载的依赖，按 runtime-deps/package-lock.json 为 linux/arm64 安装
    hub/（只进 zip，不在 runtime/ 下）    中枢服务（hub-core）的构建产物，由 hub-core 的源码构建

用法（在 hub-build 目录下）：
    python tools/build_runtime.py                          全流程
    python tools/build_runtime.py --opendesk-dir <目录>    OpenDesk 不重新克隆、构建，直接用这个检出里已有的 dist/
    python tools/build_runtime.py --registry <npm 源>      安装依赖时使用的 npm 源，默认沿用 npm 自己的配置
    python tools/build_runtime.py --force                  忽略阶段标记，每个阶段都重做

阶段依次是：取件 → rt → 依赖 → OpenDesk → 中枢服务 → 打包。每个阶段做完后在 dl/stamps/ 下留一个标记，
记下这一阶段的输入；再次运行时输入没变的阶段直接跳过。所以 hub-core 改了之后再运行，只重做
“中枢服务”和“打包”两步；下载的安装包和上游仓库的检出都留在 dl/ 下复用（dl/ 不入库）。

需要电脑上有 Node.js（22.19 及以上）、npm、Python 3.8 及以上和 git（按提交号取 OpenDesk 时用到）。
上游的 .npmrc 指定 @bitclub.ai、@opendesk-community 等几个范围的包只从 registry.npmjs.org 下载，电脑要能访问它。

外部输入的版本、下载地址和校验值都固定在 runtime.lock.json 里，内容对不上就停下来。每个文件可以配多个候选地址
（url 在前，mirrors 在后），按顺序尝试；某个地址在你们的网络下不通时，往 mirrors 里加一个能通的即可，校验值不变。
所有地址都下不下来时，可以从别的网络把文件放进 dl/ 再运行，已存在且校验值一致的文件不再下载。
更换上游版本时改 runtime.lock.json：
    OpenDesk 换一个提交号        改 opendesk.commit
    OpenDesk 改用 npm 上发布的包 把 opendesk 换成 {"source": "npm", "name": "@bitclub.ai/opendesk-cli",
                                 "version": "<版本>", "url": "<tgz 地址>", "integrity": "<sha512-…>"}，
                                 后两项用 npm view <包>@<版本> dist.tarball dist.integrity 查
    换版本之后                   依赖也要重算：在 hub-build 目录下运行
                                   node tools/generate/shrink_lock.js <上游仓库目录> runtime-deps <根包,根包,…>
                                 根包是 OpenDesk 运行时会从 node_modules 加载的包，上游新增了这类包时用
                                 tools/generate/scan_imports.js 重新穷举。算完后把 runtime.lock.json 的 runtime_deps_from_commit
                                 改成算依赖时用的提交，再到板子上重新验证
"""
import argparse
import base64
import hashlib
import io
import json
import os
import shutil
import subprocess
import sys
import tarfile
import time
import urllib.parse
import urllib.request

HUB_BUILD = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# 生成运行时时用到的其他脚本（打包、瘦身）放在 tools/generate/ 下
GENERATE = os.path.join(HUB_BUILD, 'tools', 'generate')
DL = os.path.join(HUB_BUILD, 'dl')
STAMPS = os.path.join(DL, 'stamps')
RUNTIME = os.path.join(HUB_BUILD, 'runtime')
RUNTIME_DEPS = os.path.join(HUB_BUILD, 'runtime-deps')
HUB_CORE = os.path.normpath(os.path.join(HUB_BUILD, '..', 'hub-core'))
RAWFILE = os.path.normpath(os.path.join(HUB_BUILD, '..', 'hub-app', 'entry', 'src', 'main', 'resources', 'rawfile'))
LOCK_PATH = os.path.join(HUB_BUILD, 'runtime.lock.json')
OPENDESK_SRC = os.path.join(DL, 'opendesk')
SDK_REL = os.path.join('node_modules', '@bitclub.ai', 'opendesk-plugin-sdk')
USER_AGENT = 'smart-hub-build-runtime'

# 命令行给出的选项，在 main() 里赋值
FORCE = False
REGISTRY = None
OPENDESK_DIR = None


def digest(value):
    """把能写成 JSON 的值变成一个标识，用作阶段标记里记录的输入"""
    return hashlib.sha256(json.dumps(value, sort_keys=True).encode('utf-8')).hexdigest()


def file_digest(path, algorithm='sha256'):
    h = hashlib.new(algorithm)
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def stamp_key(name):
    """阶段标记里记录的输入；没有标记时返回 None"""
    try:
        with open(os.path.join(STAMPS, name + '.json'), encoding='utf-8') as f:
            return json.load(f)['key']
    except (OSError, ValueError, KeyError):
        return None


def write_stamp(name, key):
    os.makedirs(STAMPS, exist_ok=True)
    with open(os.path.join(STAMPS, name + '.json'), 'w', encoding='utf-8') as f:
        json.dump({'key': key}, f)


def unchanged(name, key):
    """这个阶段的输入与上次完成时一致；--force 时一律当作变了"""
    return not FORCE and stamp_key(name) == key


def which(command):
    exe = shutil.which(command)
    if not exe:
        raise SystemExit('找不到 %s，请先安装并加入 PATH' % command)
    return exe


def run(*cmd, cwd=None, env=None):
    exe = which(cmd[0])
    print('    $ ' + ' '.join(cmd))
    subprocess.run([exe] + list(cmd[1:]), cwd=cwd, env=env, check=True)


def npm(*args, cwd):
    """在 cwd 下运行 npm。cwd 下没有 package.json 时 npm 会向上层目录找，改到别的工程上，所以先确认它就在 cwd 下"""
    if not os.path.isfile(os.path.join(cwd, 'package.json')):
        raise SystemExit('%s 下没有 package.json，不在这里运行 npm（否则它会改到上层目录的工程上）' % cwd)
    if REGISTRY:
        args = args + ('--registry', REGISTRY)
    run('npm', *args, cwd=cwd)


def fresh_dir(path):
    if os.path.isdir(path):
        shutil.rmtree(path)
    os.makedirs(path)


def node_version():
    out = subprocess.run([which('node'), '--version'], capture_output=True, text=True).stdout.strip()
    return tuple(int(part) for part in out.lstrip('v').split('.')[:2])


def sum_matches(path, expected):
    """expected 是 sha256 的十六进制，或 npm 的完整性值（sha512- 加 base64）"""
    if expected.startswith('sha512-'):
        got = base64.b64encode(bytes.fromhex(file_digest(path, 'sha512'))).decode('ascii')
        return 'sha512-' + got == expected
    return file_digest(path) == expected


def download(urls, dest, expected):
    """按顺序尝试各个地址，下载到 dest；dest 已存在且校验值一致时不再下载。

    国内直连 nodejs.org 常常不通，snapshot.debian.org 时通时断，所以每个地址最多试 3 次，
    不行再换下一个。校验值保证从哪个地址下载都一样。
    """
    if os.path.isfile(dest) and sum_matches(dest, expected):
        return
    part = dest + '.part'
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    for url in urls:
        for _ in range(3):
            try:
                print('    下载 %s' % url)
                request = urllib.request.Request(url, headers={'User-Agent': USER_AGENT})
                with urllib.request.urlopen(request, timeout=20) as response, open(part, 'wb') as out:
                    shutil.copyfileobj(response, out, 1 << 20)
                break
            except OSError as error:
                print('      没下下来（%s），重试' % str(error)[:120])
        else:
            continue
        if sum_matches(part, expected):
            os.replace(part, dest)
            return
        print('      内容与固定的校验值不一致，换一个地址')
    if os.path.exists(part):
        os.remove(part)
    raise SystemExit('下载失败，已尝试的地址：\n    %s\n可以从别的网络下载这个文件，放到 %s 之后再运行（校验值应为 %s）'
                     % ('\n    '.join(urls), part, expected))


def downloads(lock):
    """runtime.lock.json 里要下载的条目，依次是 Node、各个 .deb、（取自 npm 时）OpenDesk 的包。返回 [(候选地址, 本地路径, 校验值)]"""
    items = [([entry['url']] + entry.get('mirrors', []), entry['sha256']) for entry in [lock['node']] + lock['glibc']]
    opendesk = lock['opendesk']
    if opendesk['source'] == 'npm':
        items.append(([opendesk['url']], opendesk['integrity']))
    return [(urls, os.path.join(DL, urllib.parse.unquote(urls[0].rsplit('/', 1)[1])), expected) for urls, expected in items]


def stage_fetch(lock):
    for urls, path, expected in downloads(lock):
        download(urls, path, expected)


def extract_file(tf, member, dest):
    """把归档里的一个成员写成文件，沿用归档里记录的权限位"""
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    with tf.extractfile(member) as src, open(dest, 'wb') as out:
        shutil.copyfileobj(src, out)
    os.chmod(dest, member.mode & 0o777)


def node_member(tf):
    members = [m for m in tf.getmembers() if m.isfile() and m.name.endswith('/bin/node')]
    if len(members) != 1:
        raise SystemExit('Node 的压缩包里找不到 bin/node')
    return members[0]


def deb_data_tar(deb_path):
    """打开 .deb（ar 归档）里的 data.tar.*，返回可用 with 打开的 tarfile"""
    with open(deb_path, 'rb') as f:
        if f.read(8) != b'!<arch>\n':
            raise SystemExit('不是 deb 包：%s' % deb_path)
        while True:
            header = f.read(60)
            if len(header) < 60:
                break
            name = header[:16].decode('ascii').strip().rstrip('/')
            size = int(header[48:58].decode('ascii').strip())
            data = f.read(size)
            if size % 2:
                f.read(1)
            if name.startswith('data.tar'):
                return tarfile.open(fileobj=io.BytesIO(data), mode='r:*')
    raise SystemExit('deb 包里没有 data.tar：%s' % deb_path)


def select_members(tf, rules, label):
    """按 rules 从 data.tar 里挑出要放进 rt/ 的文件，返回 [(成员, 在 rt/ 下的文件名)]。

    rules：{成员路径: 在 rt/ 下的文件名}。成员路径以 / 结尾表示该目录下的全部普通文件；文件名为空表示沿用原名。
    有规则一个文件都没匹配上时报错，避免包的布局变了却悄悄少带文件。
    """
    picked = []
    used = set()
    for member in tf.getmembers():
        if not member.isfile():
            continue
        name = member.name[2:] if member.name.startswith('./') else member.name
        for rule, out_name in rules.items():
            if rule.endswith('/'):
                hit = name.startswith(rule) and '/' not in name[len(rule):]
            else:
                hit = name == rule
            if hit:
                picked.append((member, out_name or os.path.basename(name)))
                used.add(rule)
    missing = [rule for rule in rules if rule not in used]
    if missing:
        raise SystemExit('%s 里找不到 %s' % (label, '、'.join(missing)))
    return picked


def stage_rt(lock):
    key = digest([lock['node'], lock['glibc']])
    rt = os.path.join(RUNTIME, 'rt')
    if unchanged('rt', key) and os.path.isfile(os.path.join(rt, 'node')):
        print('    输入没变，跳过')
        return
    fresh_dir(rt)
    items = downloads(lock)
    with tarfile.open(items[0][1], 'r:xz') as tf:
        extract_file(tf, node_member(tf), os.path.join(rt, 'node'))
    for deb, (_, path, _) in zip(lock['glibc'], items[1:]):
        with deb_data_tar(path) as tf:
            for member, name in select_members(tf, deb['extract'], deb['package']):
                extract_file(tf, member, os.path.join(rt, name))
    print('    rt/ 下 %d 个文件' % len(os.listdir(rt)))
    write_stamp('rt', key)


def stage_deps():
    key = digest([file_digest(os.path.join(RUNTIME_DEPS, name)) for name in ('package.json', 'package-lock.json')] + [REGISTRY])
    if unchanged('deps', key) and os.path.isdir(os.path.join(RUNTIME, 'node_modules')):
        print('    输入没变，跳过')
        return
    os.makedirs(RUNTIME, exist_ok=True)
    for name in ('package.json', 'package-lock.json'):
        shutil.copy2(os.path.join(RUNTIME_DEPS, name), os.path.join(RUNTIME, name))
    # 只装 linux/arm64/glibc 平台的依赖：命令行程序按平台选择实现，在板子上没有回退
    npm('ci', '--omit=dev', '--ignore-scripts', '--os=linux', '--cpu=arm64', '--libc=glibc', cwd=RUNTIME)
    write_stamp('deps', key)


def is_inside(path, root):
    """path 是否在 root 之下"""
    try:
        return os.path.commonpath([os.path.realpath(path), os.path.realpath(root)]) == os.path.realpath(root)
    except ValueError:      # 不在同一个盘上
        return False


def ensure_checkout(repository, commit):
    """让 OPENDESK_SRC 成为一个独立的仓库，并检出 commit。

    这个目录可能位于别的仓库里面（比如 kernel_liteos_m），而 git 在当前目录找不到 .git 时会向上层目录找；
    .git 也可能是个指针文件，指向别处的仓库。一旦认错了仓库，后面的检出就会改掉外面的仓库。
    所以这里不让 git 越过 dl/ 去找仓库，只认目录自己的 .git，并且在动任何配置之前先确认
    仓库的元数据目录就在这个目录之下。
    """
    src = OPENDESK_SRC
    os.makedirs(src, exist_ok=True)
    env = dict(os.environ, GIT_CEILING_DIRECTORIES=DL)
    if not os.path.exists(os.path.join(src, '.git')):
        run('git', 'init', '-q', cwd=src, env=env)
    git_dir = git_output('rev-parse', '--absolute-git-dir', cwd=src)
    if not git_dir or not is_inside(git_dir, src):
        raise SystemExit('%s 用的仓库不在它自己的目录下（仓库在 %s）。为了不误改外面的仓库，停止'
                         % (src, git_dir or '允许范围内没有仓库'))
    # 统一按 LF 检出，产物不随各人的 autocrlf 设置变化；仓库路径较深，Windows 上要放开路径长度限制
    run('git', 'config', 'core.autocrlf', 'false', cwd=src, env=env)
    run('git', 'config', 'core.longpaths', 'true', cwd=src, env=env)
    url = git_output('remote', 'get-url', 'origin', cwd=src)
    if not url:
        run('git', 'remote', 'add', 'origin', repository, cwd=src, env=env)
    elif url != repository:
        run('git', 'remote', 'set-url', 'origin', repository, cwd=src, env=env)
    if git_output('rev-parse', 'HEAD', cwd=src) == commit and os.path.isfile(os.path.join(src, 'package.json')):
        return
    print('    获取上游提交 %s' % commit[:10])
    try:
        run('git', 'fetch', '-q', '--depth', '1', 'origin', commit, cwd=src, env=env)
        run('git', 'checkout', '-q', '--detach', 'FETCH_HEAD', cwd=src, env=env)
    except subprocess.CalledProcessError:
        raise SystemExit('取不到上游提交 %s；也可以用 --opendesk-dir 指向一份已有的上游仓库' % commit)
    if not os.path.isfile(os.path.join(src, 'package.json')):
        raise SystemExit('检出之后 %s 下没有 package.json，上游仓库的布局可能变了' % src)


def git_output(*args, cwd):
    """在 cwd 下运行 git，返回标准输出。不让 git 越过 dl/ 向上找仓库（见 ensure_checkout）"""
    env = dict(os.environ, GIT_CEILING_DIRECTORIES=DL)
    return subprocess.run([which('git')] + list(args), cwd=cwd, env=env, capture_output=True, text=True).stdout.strip()


def opendesk_files(lock):
    """确保上游的产物就绪，返回 (命令行程序, 内置插件目录, 插件 SDK 目录)"""
    opendesk = lock['opendesk']
    if OPENDESK_DIR:
        root = os.path.abspath(OPENDESK_DIR)
        return (os.path.join(root, 'dist', 'cli', 'opendesk'), os.path.join(root, 'dist', 'plugins'),
                os.path.join(root, 'packages', 'plugin-sdk'))

    if opendesk['source'] == 'npm':
        unpacked = os.path.join(DL, 'opendesk-cli-' + opendesk['version'])
        package = os.path.join(unpacked, 'package')
        if FORCE or not os.path.isfile(os.path.join(package, 'opendesk')):
            fresh_dir(unpacked)
            with tarfile.open(downloads(lock)[-1][1], 'r:gz') as tf:
                for member in tf.getmembers():
                    if member.isfile():
                        extract_file(tf, member, os.path.join(unpacked, member.name))
        return (os.path.join(package, 'opendesk'), os.path.join(package, 'dist', 'plugins'),
                os.path.join(package, 'dist', SDK_REL))

    src = OPENDESK_SRC
    ensure_checkout(opendesk['repository'], opendesk['commit'])
    commit = opendesk['commit']
    if FORCE or not unchanged('opendesk-install', commit) or not os.path.isdir(os.path.join(src, 'node_modules')):
        # 不执行安装脚本：命令行程序的构建用不到 Electron 的二进制，也用不到原生模块的编译
        npm('install', '--ignore-scripts', '--prefer-offline', '--no-audit', '--no-fund', cwd=src)
        write_stamp('opendesk-install', commit)
    built = os.path.join(src, 'dist', 'cli', 'opendesk')
    if FORCE or not unchanged('opendesk-build', commit) or not os.path.isfile(built):
        # 与上游的 npm run build-cli 相同，只是省掉不影响产物的类型检查
        npm('run', 'build:plugin-sdk', cwd=src)
        run('node', '--import', 'tsx', 'scripts/build-builtin-plugins.ts', cwd=src)
        run('node', '--import', 'tsx', 'esbuild.config.ts', cwd=src)
        write_stamp('opendesk-build', commit)
    return built, os.path.join(src, 'dist', 'plugins'), os.path.join(src, 'packages', 'plugin-sdk')


def stage_opendesk(lock):
    key = digest([lock['opendesk'], OPENDESK_DIR])
    cli = os.path.join(RUNTIME, 'cli', 'opendesk')
    sdk = os.path.join(RUNTIME, SDK_REL, 'package.json')
    if unchanged('opendesk', key) and all(os.path.exists(p) for p in (cli, os.path.join(RUNTIME, 'plugins'), sdk)):
        print('    输入没变，跳过')
        return
    program, plugins, sdk_src = opendesk_files(lock)
    for path in (program, plugins, sdk_src):
        if not os.path.exists(path):
            raise SystemExit('上游的产物不完整，缺少 %s' % path)
    fresh_dir(os.path.dirname(cli))
    shutil.copy2(program, cli)
    os.chmod(cli, 0o755)
    fresh_dir(os.path.join(RUNTIME, 'plugins'))
    shutil.copytree(plugins, os.path.join(RUNTIME, 'plugins'), dirs_exist_ok=True)
    fresh_dir(os.path.join(RUNTIME, SDK_REL))
    for name in ('package.json', 'dist'):
        src = os.path.join(sdk_src, name)
        if os.path.isdir(src):
            shutil.copytree(src, os.path.join(RUNTIME, SDK_REL, name))
        else:
            shutil.copy2(src, os.path.join(RUNTIME, SDK_REL, name))
    # 去掉其它平台的原生包、文档和映射文件
    run(sys.executable, os.path.join(GENERATE, 'prune_tree.py'), os.path.join(RUNTIME, 'node_modules'))
    write_stamp('opendesk', key)


def stage_hub():
    key = digest([file_digest(os.path.join(HUB_CORE, 'package-lock.json')), REGISTRY])
    if FORCE or not unchanged('hub-install', key) or not os.path.isdir(os.path.join(HUB_CORE, 'node_modules')):
        npm('ci', cwd=HUB_CORE)
        write_stamp('hub-install', key)
    npm('run', 'build', cwd=HUB_CORE)


def stage_zip():
    out = os.path.join(RAWFILE, 'agent-runtime.zip')
    os.makedirs(RAWFILE, exist_ok=True)
    run(sys.executable, os.path.join(GENERATE, 'assemble_zip.py'), RUNTIME, out,
        '--version-out', os.path.join(RAWFILE, 'agent-runtime.version'), '--hub', os.path.join(HUB_CORE, 'dist'))
    return out


def check_deps_origin(lock):
    """runtime-deps 的依赖清单是从某个上游提交算出来的；这次的 OpenDesk 不是取自这个提交时提醒一句"""
    origin = lock.get('runtime_deps_from_commit')
    if OPENDESK_DIR and os.path.exists(os.path.join(OPENDESK_DIR, '.git')):
        commit = subprocess.run([which('git'), 'rev-parse', 'HEAD'], cwd=OPENDESK_DIR, capture_output=True, text=True).stdout.strip()
    else:
        # 不知道这个检出停在哪个提交，或 OpenDesk 取自 npm：按“对不上”处理
        commit = lock['opendesk'].get('commit')
    if commit != origin:
        print('提醒：runtime-deps 的依赖清单取自上游提交 %s，这次的 OpenDesk 不是取自这个提交。'
              '长期这样用之前请重算依赖（方法见本脚本的开头）' % origin, file=sys.stderr)


def main():
    global FORCE, REGISTRY, OPENDESK_DIR
    parser = argparse.ArgumentParser(description='生成 Agent 运行时和应用安装包里的 agent-runtime.zip')
    parser.add_argument('--opendesk-dir', help='现成的上游仓库目录（已构建过 dist/），不再克隆、构建上游')
    parser.add_argument('--registry', help='安装依赖时使用的 npm 源，默认沿用 npm 自己的配置')
    parser.add_argument('--force', action='store_true', help='忽略阶段标记，每个阶段都重做')
    args = parser.parse_args()
    FORCE, REGISTRY, OPENDESK_DIR = args.force, args.registry, args.opendesk_dir

    with open(LOCK_PATH, encoding='utf-8') as f:
        lock = json.load(f)
    for command in ('node', 'npm'):
        which(command)
    if not OPENDESK_DIR and lock['opendesk']['source'] == 'git':
        which('git')
    version = node_version()
    if version < (22, 19):
        raise SystemExit('需要 Node.js 22.19 或更高，当前是 %s.%s' % version)
    check_deps_origin(lock)

    stages = [
        ('取件', lambda: stage_fetch(lock)),
        ('rt', lambda: stage_rt(lock)),
        ('依赖', stage_deps),
        ('OpenDesk', lambda: stage_opendesk(lock)),
        ('中枢服务', stage_hub),
        ('打包', stage_zip),
    ]
    out = None
    for name, stage in stages:
        print('==> %s' % name)
        start = time.time()
        result = stage()
        if result:
            out = result
        print('    用时 %.0f 秒' % (time.time() - start))

    print('\n运行时包：%s（%.1f MB）' % (out, os.path.getsize(out) / 1048576))
    print('接下来：在 hub-app 目录下运行 tools/build.sh 构建应用')


if __name__ == '__main__':
    main()
