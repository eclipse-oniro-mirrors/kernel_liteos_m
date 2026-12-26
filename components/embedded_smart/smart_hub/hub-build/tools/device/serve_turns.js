// 通过 OpenCode 兼容接口向常驻的 OpenDesk 服务连续发几轮对话，统计每轮耗时。
// 用法：node serve_turns.js <baseUrl> [轮数]
'use strict';
const base = process.argv[2] || 'http://127.0.0.1:4096';
const rounds = Number(process.argv[3] || 3);
const prompts = [
  '你好，请只回复数字：3+4等于几？',
  '请用一句话介绍你自己。',
  '我家客厅的灯现在开着，帮我把它们都关掉。先告诉我你打算怎么做，一句话。',
  '把下面这句话翻译成英文：今天天气很好。',
];

async function call(method, p, body) {
  const t = Date.now();
  const r = await fetch(base + p, {
    method,
    headers: { 'content-type': 'application/json' },
    body: body === undefined ? undefined : JSON.stringify(body),
    signal: AbortSignal.timeout(180000),
  });
  const text = await r.text();
  let json = null;
  try {
    json = JSON.parse(text);
  } catch (_) {
    /* 非 JSON */
  }
  return { status: r.status, ms: Date.now() - t, json, text: text.slice(0, 300) };
}

function replyText(msg) {
  const parts = (msg && msg.parts) || [];
  return parts.filter((x) => x.type === 'text').map((x) => x.text).join('').trim().slice(0, 200);
}

(async () => {
  const s = await call('POST', '/session', {});
  if (!s.json || !s.json.id) {
    console.log('创建会话失败:', s.status, s.text);
    return;
  }
  const id = s.json.id;
  console.log('会话:', id, '（%dms）', s.ms);
  for (let i = 0; i < Math.min(rounds, prompts.length); i++) {
    const m = await call('POST', `/session/${id}/message`, { parts: [{ type: 'text', text: prompts[i] }] });
    const text = replyText(m.json) || (m.json && m.json.error) || m.text;
    console.log(`第${i + 1}轮 ${m.ms}ms HTTP ${m.status} | 问: ${prompts[i].slice(0, 22)} | 答: ${text}`);
  }
  const d = await call('DELETE', `/session/${id}`);
  console.log('删除会话:', d.status);
})().catch((e) => console.log('失败:', e.message, e.cause ? String(e.cause) : ''));
