// 构建脚本：把 src/cli.ts 打包成一个文件 dist/hub.js，并复制 Agent 一侧要用到的 agent-files/。
// 用法：node build.mjs
// 板子上只需要运行时包里的 Node，不需要另外安装依赖，所以全部依赖都打包进去。
import esbuild from 'esbuild';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.dirname(fileURLToPath(import.meta.url));
const dist = path.join(root, 'dist');

fs.rmSync(dist, { recursive: true, force: true });
fs.mkdirSync(dist, { recursive: true });

const result = await esbuild.build({
  entryPoints: [path.join(root, 'src', 'cli.ts')],
  outfile: path.join(dist, 'hub.js'),
  bundle: true,
  platform: 'node',
  target: 'node22',
  format: 'cjs',
  sourcemap: false,
  legalComments: 'none',
  logLevel: 'warning',
  metafile: true,
  banner: { js: '#!/usr/bin/env node' },
});

// hub.js 与 agent-files/、defaults/ 要放在一起：程序启动时在自己所在的目录下找这两个目录
fs.cpSync(path.join(root, 'agent-files'), path.join(dist, 'agent-files'), { recursive: true });
fs.cpSync(path.join(root, 'defaults'), path.join(dist, 'defaults'), { recursive: true });
// 程序版本写在 src/version.ts 中，与 package.json 保持一致
const declared = /VERSION = '([^']+)'/.exec(fs.readFileSync(path.join(root, 'src', 'version.ts'), 'utf8'))?.[1];
const pkgVersion = JSON.parse(fs.readFileSync(path.join(root, 'package.json'), 'utf8')).version;
if (declared !== pkgVersion) throw new Error(`src/version.ts 中的 VERSION（${declared}）与 package.json 的版本（${pkgVersion}）不一致`);
// 有了这个文件，hub.js 放进任何目录都会被 Node 当作 CommonJS 模块加载
fs.writeFileSync(path.join(dist, 'package.json'), JSON.stringify({ name: 'hub-core-dist', private: true }, null, 2) + '\n');

const bytes = Object.values(result.metafile.outputs).reduce((sum, output) => sum + output.bytes, 0);
console.log(`已生成 ${path.relative(root, path.join(dist, 'hub.js'))}（${(bytes / 1024).toFixed(0)} KB）以及 dist/agent-files/、dist/defaults/`);
