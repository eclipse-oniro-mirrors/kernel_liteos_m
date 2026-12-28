// 在目标板上逐个验证原生/关键依赖能否加载。用法：node native_check.js <runtime 根目录>
'use strict';
const path = require('node:path');
const { createRequire } = require('node:module');
const root = path.resolve(process.argv[2] || '.');
const nm = path.join(root, 'cli', 'node_modules');
const req = createRequire(path.join(root, 'cli', 'opendesk'));
const out = {};
function check(name, probe) {
  const t = Date.now();
  try {
    const m = req(name);
    let extra = '';
    if (probe) extra = probe(m) || '';
    out[name] = 'OK ' + (Date.now() - t) + 'ms ' + extra;
  } catch (e) {
    out[name] = 'FAIL ' + (e.code || '') + ' ' + String(e.message).slice(0, 240);
  }
}
check('better-sqlite3', (m) => {
  const db = new m(':memory:');
  db.exec('CREATE TABLE t(a INTEGER)');
  db.prepare('INSERT INTO t VALUES (?)').run(42);
  const row = db.prepare('SELECT sqlite_version() AS v, (SELECT a FROM t) AS a').get();
  return 'sqlite ' + row.v + ' query=' + row.a;
});
check('sqlite-vec', (m) => 'keys=' + Object.keys(m).join(','));
check('@opendesk-community/lancedb', (m) => 'keys=' + Object.keys(m).slice(0, 6).join(','));
check('@node-rs/jieba', (m) => {
  const J = m.Jieba || (m.default && m.default.Jieba);
  // 词典与上游用法一致：require('@node-rs/jieba/dict').dict
  const dict = req('@node-rs/jieba/dict').dict;
  const j = J ? J.withDict(dict) : null;
  return j ? 'cut=' + j.cut('家庭智能中枢今天天气不错', true).join('/') : 'keys=' + Object.keys(m).join(',');
});
check('@napi-rs/canvas', (m) => 'canvas=' + m.createCanvas(16, 16).width);
check('node-sqlite3-wasm', (m) => 'keys=' + Object.keys(m).join(','));
check('jieba-wasm', (m) => 'keys=' + Object.keys(m).slice(0, 6).join(','));
check('hnsw', (m) => 'keys=' + Object.keys(m).slice(0, 6).join(','));
check('apache-arrow', (m) => 'tables ok');
check('unpdf', (m) => 'keys=' + Object.keys(m).slice(0, 4).join(','));
check('@earendil-works/pi-tui', (m) => 'keys=' + Object.keys(m).length);
out._rss_mb = Math.round(process.memoryUsage().rss / 1048576);
console.log(JSON.stringify(out, null, 1));
