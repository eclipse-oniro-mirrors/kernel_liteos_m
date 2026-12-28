// 用 acorn 解析 esbuild 产物，穷举运行时会从 node_modules 加载的包。
// 用法：node scan_imports.js <acorn-dir> <bundle>
// 覆盖：静态 import、import()、require("x")、createRequire 派生别名（按作用域解析，避免压缩名误判）。
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const acorn = require(path.join(process.argv[2], 'dist/acorn.js'));
const src = fs.readFileSync(process.argv[3], 'utf8');
const ast = acorn.parse(src, { ecmaVersion: 'latest', sourceType: 'module', allowHashBang: true });

const FN = { FunctionDeclaration: 1, FunctionExpression: 1, ArrowFunctionExpression: 1 };
function memberName(m) {
  return m && m.type === 'MemberExpression' && !m.computed && m.property.type === 'Identifier' ? m.property.name : null;
}
function unwrap(t) {
  while (t && /(?:AsExpression|ChainExpression|ParenthesizedExpression|NonNullExpression)$/.test(t.type || '')) t = t.expression;
  return t;
}
//callee 是否指向 createRequire 本身
function calleeOf(node) {
  node = unwrap(node);
  return node && node.type === 'CallExpression' ? node.callee : null;
}
function scopeOf(node) {
  for (let s = node.__scope; s; s = s.parent) {
    // nop
  }
  return node.__scope;
}
function lookup(scope, name) {
  for (let s = scope; s; s = s.parent) {
    if (s.bindings.has(name)) return s.bindings.get(name);
  }
  return null;
}

// pass 1：建立作用域与绑定
const assignments = [];
let cur = { parent: null, bindings: new Map() };
ast.__scope = cur;
{
  const stack = [ast];
  while (stack.length) {
    const n = stack.pop();
    if (!n || typeof n.type !== 'string') continue;
    let scope = n.__scope || cur;
    if (FN[n.type]) {
      // 函数名绑定在外层作用域，形参绑定在函数自己的作用域
      const outer = scope;
      scope = { parent: outer, bindings: new Map() };
      if (n.type === 'FunctionDeclaration' && n.id) {
        outer.bindings.set(n.id.name, { kind: 'fn', node: n });
      }
      for (const p of n.params) if (p.type === 'Identifier') scope.bindings.set(p.name, { kind: 'other' });
    }
    n.__scope = scope;
    switch (n.type) {
      case 'ImportSpecifier':
        cur.bindings.set(n.local.name, {
          kind: memberName(n.imported) === 'createRequire' || n.imported.name === 'createRequire' ? 'creq' : 'other',
        });
        break;
      case 'ImportDefaultSpecifier':
      case 'ImportNamespaceSpecifier':
        cur.bindings.set(n.local.name, { kind: 'other' });
        break;
      case 'VariableDeclarator':
        if (n.id.type === 'Identifier') {
          const init = unwrap(n.init);
          const c = init && init.type === 'CallExpression' ? calleeOf(init) : null;
          const cname = c && c.type === 'Identifier' ? c.name : null;
          const ckind = cname ? (lookup(scope, cname) || { kind: cname === 'require' ? 'alias' : null }).kind : null;
          scope.bindings.set(n.id.name, { kind: ckind === 'creq' ? 'alias' : 'other', hasInit: !!n.init });
        }
        break;
      case 'AssignmentExpression':
        if (n.left.type === 'Identifier' && n.operator === '=') assignments.push(n);
        break;
      case 'CatchClause':
        if (n.param && n.param.type === 'Identifier') scope.bindings.set(n.param.name, { kind: 'other' });
        break;
      case 'ClassDeclaration':
        if (n.id) scope.bindings.set(n.id.name, { kind: 'other' });
        break;
      default:
    }
    for (const k in n) {
      if (k === 'type' || k === 'start' || k === 'end' || k === '__scope') continue;
      const v = n[k];
      if (v && typeof v.type === 'string') stack.push(v);
      else if (Array.isArray(v)) for (const e of v) if (e && typeof e.type === 'string') stack.push(e);
    }
  }
}
// 顶层别名声明的名字（var a,b,c=L(()=>{...}) 里在惰性初始化函数内赋值）
for (const a of assignments) {
  const b = lookup(a.__scope, a.left.name);
  const init = unwrap(a.right);
  const c = init && init.type === 'CallExpression' ? calleeOf(init) : null;
  if (!b || b.kind !== 'other' || b.hasInit || !c || c.type !== 'Identifier') continue;
  const cb = lookup(a.__scope, c.name);
  if (cb && cb.kind === 'creq') b.kind = 'alias';
}
// 包装函数：function f(a){ return ALIAS(a) }  —— f 同样视为 require 别名
{
  const stack = [ast];
  let changed = true;
  while (changed) {
    changed = false;
    while (stack.length) {
      const n = stack.pop();
      if (!n || typeof n.type !== 'string') continue;
      if (FN[n.type] && n.params.length === 1 && n.params[0].type === 'Identifier') {
        const p = n.params[0].name;
        let ret = n.body.type === 'ReturnStatement' ? unwrap(n.body.argument) : (n.body.type !== 'BlockStatement' ? unwrap(n.body) : null);
        if (ret && ret.type === 'CallExpression' && ret.callee.type === 'Identifier' && ret.arguments.length === 1 &&
            ret.arguments[0].type === 'Identifier' && ret.arguments[0].name === p) {
          const tb = lookup(n.__scope, ret.callee.name);
          const self = n.id ? lookup(n.__scope, n.id.name) : null;
          if (tb && (tb.kind === 'alias') && self && self.kind !== 'alias') { self.kind = 'alias'; changed = true; }
        }
      }
      for (const k in n) {
        if (k === 'type' || k === 'start' || k === 'end' || k === '__scope') continue;
        const v = n[k];
        if (v && typeof v.type === 'string') stack.push(v);
        else if (Array.isArray(v)) for (const e of v) if (e && typeof e.type === 'string') stack.push(e);
      }
    }
    if (changed) stack.push(ast);
  }
}

// pass 2：收集调用
const staticSpecs = new Map();
const calls = [];
{
  const stack = [ast];
  while (stack.length) {
    const n = stack.pop();
    if (!n || typeof n.type !== 'string') continue;
    if (n.type === 'ImportDeclaration' || n.type === 'ExportAllDeclaration' || (n.type === 'ExportNamedDeclaration' && n.source)) {
      staticSpecs.set(n.source.value, (staticSpecs.get(n.source.value) || 0) + 1);
    } else if (n.type === 'ImportExpression') {
      calls.push({ via: 'import', arg: n.source, node: n });
    } else if (n.type === 'CallExpression' && n.callee.type === 'Identifier') {
      const name = n.callee.name;
      const b = lookup(n.__scope, name);
      const isAlias = b ? b.kind === 'alias' : name === 'require';
      if (isAlias) calls.push({ via: name, arg: n.arguments[0], node: n });
    }
    for (const k in n) {
      if (k === 'type' || k === 'start' || k === 'end' || k === '__scope') continue;
      const v = n[k];
      if (v && typeof v.type === 'string') stack.push(v);
      else if (Array.isArray(v)) for (const e of v) if (e && typeof e.type === 'string') stack.push(e);
    }
  }
}

const builtin = new Set(require('node:module').builtinModules);
const pkgs = new Map();
const dynamic = [];
const add = (spec, count) => {
  if (spec.startsWith('.') || spec.startsWith('/') || spec.startsWith('node:') || builtin.has(spec)) return;
  pkgs.set(spec, (pkgs.get(spec) || 0) + count);
};
for (const [spec, count] of staticSpecs) add(spec, count);
for (const c of calls) {
  const a = c.arg;
  if (a && a.type === 'Literal' && typeof a.value === 'string') add(a.value, 1);
  else {
    const line = src.slice(0, c.node.start).split('\n').length;
    dynamic.push({ via: c.via, line, snippet: src.slice(c.node.start, c.node.start + 120).replace(/\s+/g, ' ') });
  }
}
console.log('--- 运行时从 node_modules 加载的包（字符串实参，%d 个）---', pkgs.size);
for (const [k, v] of [...pkgs].sort()) console.log('  x%d %s', v, k);
console.log('\n--- 参数不是字符串字面量的调用（%d 处）---', dynamic.length);
for (const d of dynamic) console.log('  L%d via %s: %s', d.line, d.via, d.snippet);
