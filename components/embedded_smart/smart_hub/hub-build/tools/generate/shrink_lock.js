// 从上游 package-lock.json 裁出「运行时根包 + 全部传递依赖」的子图，
// 生成可直接 npm ci 的 package.json + package-lock.json（版本与上游逐个一致，嵌套路径原样保留）。
// 用法：node shrink_lock.js <上游仓库目录> <输出目录> <根包1,根包2,...>
'use strict';
const fs = require('node:fs');
const path = require('node:path');

const [, , repoDir, outDir, rootsCsv] = process.argv;
const roots = rootsCsv.split(',').map((s) => s.trim()).filter(Boolean);
const lock = JSON.parse(fs.readFileSync(path.join(repoDir, 'package-lock.json'), 'utf8'));
const pkgs = lock.packages;

// 与 Node 解析规则一致：先找就近的 node_modules，再逐级向外
function resolveName(fromPath, name) {
  let dir = fromPath;
  for (;;) {
    const cand = (dir ? dir + '/' : '') + 'node_modules/' + name;
    if (pkgs[cand]) return cand;
    if (!dir) return null;
    const i = dir.lastIndexOf('/node_modules/');
    dir = i === -1 ? '' : dir.slice(0, i);
  }
}

const keep = new Map();
const missing = [];
function visit(p) {
  if (keep.has(p)) return;
  const e = pkgs[p];
  keep.set(p, e);
  if (e.link && typeof e.resolved === 'string' && pkgs[e.resolved]) {
    visit(e.resolved);
    return;
  }
  const names = new Set([
    ...Object.keys(e.dependencies || {}),
    ...Object.keys(e.optionalDependencies || {}),
    ...Object.keys(e.peerDependencies || {}),
  ]);
  for (const n of names) {
    const r = resolveName(p, n);
    if (r) {
      visit(r);
    } else {
      const optionalPeer = e.peerDependenciesMeta && e.peerDependenciesMeta[n] && e.peerDependenciesMeta[n].optional;
      if (!optionalPeer) missing.push(`${p} -> ${n}`);
    }
  }
}

const deps = {};
for (const r of roots) {
  const p = 'node_modules/' + r;
  const e = pkgs[p];
  if (!e) throw new Error('上游锁文件里找不到根包: ' + r);
  deps[r] = e.version;
  visit(p);
}

const packages = {};
for (const [p, e] of keep) packages[p] = e;
packages[''] = { name: 'hub-runtime', version: '0.0.0', dependencies: deps };

// 上游 overrides 决定了依赖「改道」后的真实版本（如 agent-gate 的 better-sqlite3@^12 改道到根包版本）。
// 只保留闭包内包用得到的规则，且规则里 $引用 的根依赖必须仍在子图中。
const upstreamOverrides = JSON.parse(fs.readFileSync(path.join(repoDir, 'package.json'), 'utf8')).overrides || {};
const overrides = {};
const dollarRefs = (v, out) => {
  if (typeof v === 'string') {
    if (v.startsWith('$')) out.push(v.slice(1));
  } else if (v && typeof v === 'object') {
    for (const x of Object.values(v)) dollarRefs(x, out);
  }
  return out;
};
for (const [pkg, rule] of Object.entries(upstreamOverrides)) {
  const used = pkg === '' || keep.has('node_modules/' + pkg) ||
    Object.keys(keep).some((p) => p.endsWith('/node_modules/' + pkg));
  const refs = dollarRefs(rule, []);
  if (used && refs.every((r) => deps[r])) overrides[pkg] = rule;
}

fs.mkdirSync(outDir, { recursive: true });
fs.writeFileSync(path.join(outDir, 'package.json'), JSON.stringify({
  name: 'hub-runtime', version: '0.0.0', private: true, description: 'OpenDesk CLI 运行时依赖（从上游锁文件裁剪）', dependencies: deps, overrides,
}, null, 2) + '\n');
fs.writeFileSync(path.join(outDir, 'package-lock.json'), JSON.stringify({
  name: 'hub-runtime', version: '0.0.0', lockfileVersion: lock.lockfileVersion, requires: true, packages,
}, null, 2) + '\n');

const byPlatform = {};
let n = 0;
for (const [p, e] of keep) {
  if (!p) continue;
  n++;
  const os = (e.os || ['*']).join('|');
  const cpu = (e.cpu || ['*']).join('|');
  const key = `${os}/${cpu}`;
  byPlatform[key] = (byPlatform[key] || 0) + 1;
}
console.log('根包:', roots.join(', '));
console.log('闭包包数:', n);
console.log('按平台约束统计:', JSON.stringify(byPlatform));
console.log('解析不到的依赖（非可选 peer）:', missing.length ? missing : '无');
console.log('沿用的上游 overrides:', JSON.stringify(overrides));
