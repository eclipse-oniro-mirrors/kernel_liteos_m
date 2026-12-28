"""把已验证的运行时打进应用安装包用的 agent-runtime.zip，并生成版本标识文件。

压缩包内容（解压到应用沙箱根目录）：
    rt/  cli/  node_modules/  plugins/           来自运行时目录
    hub/                                        来自 --hub 指定的目录，也就是中枢服务（hub-core）的构建产物：
                                                hub.js、package.json、agent-files/、defaults/
    cfg/setting.json                           仅当指定 --config 时加入（调试期可直接带上可用的模型配置）

版本标识：压缩包内容的 sha256，写入 --version-out 指定的文件（放在 rawfile 下，
应用启动时与沙箱内的 .runtime-version 比较，不一致就重新解压）。

用法：assemble_zip.py <runtime 目录> <输出 zip> --version-out <版本文件> [--config <setting.json>] [--hub <hub-core 的 dist 目录>]

通常由 tools/build_runtime.py 在最后一步调用。单独运行时分两步（在 hub-build 目录下执行）：
  1. 在 hub-core 目录下运行 npm run build，得到 dist/，其中有 hub.js、package.json、agent-files/、defaults/
  2. python tools/generate/assemble_zip.py runtime ../hub-app/entry/src/main/resources/rawfile/agent-runtime.zip
           --version-out ../hub-app/entry/src/main/resources/rawfile/agent-runtime.version --hub ../hub-core/dist
     调试期需要带上可用的模型配置时，再加 --config cfg/setting.json
hub.js 运行时在它自己所在的目录下找 agent-files/ 和 defaults/，所以这四样必须放在同一个目录下。
--hub 指定的目录里缺少任何一样都会报错。不指定 --hub 时压缩包里没有 hub/，应用启动时中枢服务会因找不到
hub.js 而启动失败；版本标识随压缩包内容变化，所以 hub-core 更新之后重新打包，应用下次启动就会更新中枢服务。
"""
import hashlib
import os
import sys
import zipfile

runtime, out = sys.argv[1], sys.argv[2]
version_out = None
config = None
hub = None
args = sys.argv[3:]
while args:
    if args[0] == '--version-out':
        version_out = args[1]
        args = args[2:]
    elif args[0] == '--config':
        config = args[1]
        args = args[2:]
    elif args[0] == '--hub':
        hub = args[1]
        args = args[2:]
    else:
        raise SystemExit('未知参数: %s' % args[0])
if not version_out:
    raise SystemExit('必须用 --version-out 指定版本文件的位置')

# 运行时目录里不属于安装包的内容：cfg 由应用自己生成，tmp/logs/cache 是运行产物
SKIP_TOP_DIRS = {'cfg', 'tmp', 'logs', 'cache'}

# 中枢服务的构建产物。hub.js 运行时在它自己所在的目录下找 agent-files/ 和 defaults/
HUB_ITEMS = ('hub.js', 'package.json', 'agent-files', 'defaults')


def add_hub(archive, hub_dir):
    """把中枢服务的构建产物放进压缩包的 hub/ 目录，返回写入的文件数。四样缺少任何一样都报错"""
    missing = [name for name in HUB_ITEMS if not os.path.exists(os.path.join(hub_dir, name))]
    if missing:
        raise SystemExit('中枢服务的构建产物不完整，缺少 %s（--hub 指定的目录：%s）' % ('、'.join(missing), hub_dir))
    count = 0
    for name in HUB_ITEMS:
        full = os.path.join(hub_dir, name)
        if not os.path.isdir(full):
            archive.write(full, 'hub/' + name)
            count += 1
            continue
        for root, dirs, files in os.walk(full):
            dirs.sort()
            rel = os.path.relpath(root, hub_dir).replace(os.sep, '/')
            for f in sorted(files):
                archive.write(os.path.join(root, f), 'hub/' + rel + '/' + f)
                count += 1
    return count


n = 0
z = zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=6)
for root, dirs, files in os.walk(runtime):
    rel = os.path.relpath(root, runtime).replace(os.sep, '/')
    top = rel.split('/')[0] if rel != '.' else ''
    if top in SKIP_TOP_DIRS:
        dirs[:] = []
        continue
    for f in sorted(files):
        arc = (rel + '/' + f) if rel != '.' else f
        if arc.count('/') == 0:
            # 顶层散文件（脚本、日志、清单）不进包，安装包只含 rt/ cli/ 等目录
            continue
        z.write(os.path.join(root, f), arc)
        n += 1
hub_files = 0
if hub:
    hub_files = add_hub(z, hub)
if config:
    z.write(config, 'cfg/setting.json')
    n += 1
z.close()

with open(out, 'rb') as f:
    digest = hashlib.sha256(f.read()).hexdigest()
with open(version_out, 'w', encoding='utf-8') as f:
    f.write(digest + '\n')
print('entries:', n + hub_files, '| zip MB:', round(os.path.getsize(out) / 1048576, 1), '| version:', digest[:16],
      '| config:', 'yes' if config else 'no', '| hub:', hub_files if hub else 'no')
if not hub:
    print('警告：没有指定 --hub，压缩包里没有中枢服务（hub/）', file=sys.stderr)
