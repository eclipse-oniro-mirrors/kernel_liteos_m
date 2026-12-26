// 板子联网自检：DNS 解析、TCP 连接、HTTPS 请求（不携带密钥）。
// 用法：node net_check.js [网关地址[:端口]]
//   网关：板子经网线使用电脑共享的网络时，指电脑的地址。Windows 的网络共享固定使用 192.168.137.1，
//         所以不带参数时检查的是它（端口 445）。板子接在别的网络上时，把它的网关地址作为参数给出，
//         例如：node net_check.js 192.168.1.1:53
'use strict';
const dns = require('node:dns').promises;
const net = require('node:net');

function tcpConnect(host, port) {
  return new Promise((resolve) => {
    const t = Date.now();
    const s = net.connect({ host, port, timeout: 5000 });
    s.on('connect', () => { s.destroy(); resolve('OK ' + (Date.now() - t) + 'ms'); });
    s.on('timeout', () => { s.destroy(); resolve('超时'); });
    s.on('error', (e) => resolve('失败 ' + e.code));
  });
}

(async () => {
  const out = {};
  out.time = new Date().toISOString();
  try {
    out.dns_lookup = (await dns.lookup('api.deepseek.com')).address;
  } catch (e) {
    out.dns_lookup = '失败 ' + e.code + ' ' + e.message;
  }
  try {
    out.dns_resolve4 = await dns.resolve4('api.deepseek.com');
  } catch (e) {
    out.dns_resolve4 = '失败 ' + e.code + ' ' + e.message;
  }
  const gateway = (process.argv[2] || '192.168.137.1:445').split(':');
  out.tcp_gateway = await tcpConnect(gateway[0], Number(gateway[1] || 445));
  out.tcp_223_5_5_5_443 = await tcpConnect('223.5.5.5', 443);
  out.tcp_114_114_114_114_53 = await tcpConnect('114.114.114.114', 53);
  try {
    const r = await fetch('https://api.deepseek.com/v1/models', { signal: AbortSignal.timeout(10000) });
    out.https_deepseek = 'HTTP ' + r.status;
  } catch (e) {
    out.https_deepseek = '失败 ' + (e.cause ? (e.cause.code + ' ' + e.cause.message) : e.message);
  }
  console.log(JSON.stringify(out, null, 1));
})();
