'use strict';

/* ============================================================
 * SmartHome 测试模拟器前端
 * 数据全部来自 hub-core 的 /sim 接口（经本服务器的 /api 代理）
 * ============================================================ */

const ROOM_META = {
  hallway: { name: '玄关' },
  study: { name: '书房' },
  living: { name: '客厅' },
  kitchen: { name: '厨房' },
};
const ROOM_ORDER = ['hallway', 'study', 'living', 'kitchen'];
const PROP_LABEL = {
  switch: '开关',
  brightness: '亮度',
  open: '门磁',
  locked: '门锁',
  presence: '有人',
  illuminance: '照度',
  temperature: '温度',
  speed: '档位',
  alarm: '报警',
};
const SOURCE_LABEL = {
  device: '设备',
  perception: '识别',
  rule: '规则',
  clock: '时钟',
  profile: '档案',
  identity: '身份',
  simulator: '模拟',
};
const EVENT_LABEL = { smokeAlarm: '烟雾报警' };
const ACTIVITIES = ['读书', '观影', '办公', '就餐', '睡眠', '其他'];
const ACTIVITY_TTL_MS = 10 * 60 * 1000;
const POLL_INTERVAL_MS = 600;

const app = {
  hubUrl: '',
  state: null,
  connected: false,
  hadError: false,
  clockOffset: 0,
  deviceSig: '',
  deviceViews: new Map(),
  floorSig: '',
  floorView: null,
  signalSig: '',
  signalKeysSig: '',
  rulesSig: '',
  activityRoomsSig: '',
  activityViews: new Map(),
  pending: new Map(),
  seenEvents: new Set(),
  eventCount: 0,
  filter: '',
  pollTimer: null,
  pollBusy: false,
  pollAgain: false,
  chatBusy: false,
  chatMessages: [],
  chatTimer: null,
  chatStartedAt: 0,
};

/* ---------- 基础工具 ---------- */

const $ = (selector, root = document) => root.querySelector(selector);

function esc(value) {
  return String(value).replace(/[&<>"']/g, (ch) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[ch]));
}

function pad2(number) {
  return String(number).padStart(2, '0');
}

function clockText(timestamp) {
  const date = new Date(timestamp);
  return `${pad2(date.getHours())}:${pad2(date.getMinutes())}:${pad2(date.getSeconds())}`;
}

function durationText(ms) {
  if (ms == null || !Number.isFinite(ms)) return '不限';
  if (ms < 60000) return `${Math.max(1, Math.round(ms / 1000))}秒`;
  if (ms < 3600000) return `${Math.round(ms / 60000)}分钟`;
  return `${(ms / 3600000).toFixed(1)}小时`;
}

function roomName(room) {
  return ROOM_META[room]?.name ?? room;
}

function orderedRooms(state) {
  const rooms = [...(state.rooms ?? [])];
  for (const device of state.devices ?? []) if (!rooms.includes(device.room)) rooms.push(device.room);
  return rooms;
}

function valuesOf(device) {
  const out = {};
  for (const [name, record] of Object.entries(device.state ?? {})) out[name] = record.value;
  return out;
}

function hasProp(device, name) {
  return (device.capability?.properties ?? []).some((property) => property.name === name);
}

function getProp(device, name) {
  return (device.capability?.properties ?? []).find((property) => property.name === name);
}

function boolLabels(name) {
  switch (name) {
    case 'open':
      return ['已打开', '已关闭'];
    case 'locked':
      return ['已上锁', '已解锁'];
    case 'presence':
      return ['有人', '无人'];
    case 'alarm':
      return ['报警中', '正常'];
    default:
      return ['开', '关'];
  }
}

function formatPropValue(name, value, prop) {
  if (value === undefined || value === null) return '—';
  if (typeof value === 'boolean') {
    const labels = boolLabels(name);
    return value ? labels[0] : labels[1];
  }
  if (typeof value === 'number') return `${value}${prop?.unit ?? ''}`;
  return String(value);
}

function formatSignalValue(value) {
  if (typeof value === 'boolean') return value ? 'true' : 'false';
  if (typeof value === 'number') return String(value);
  return String(value);
}

function parseSignalValue(text) {
  const trimmed = text.trim();
  if (trimmed === 'true') return true;
  if (trimmed === 'false') return false;
  if (/^-?\d+(?:\.\d+)?$/.test(trimmed)) return Number(trimmed);
  return text;
}

function rangeStep(prop) {
  const span = (prop.max ?? 100) - (prop.min ?? 0);
  return span > 200 ? 10 : 1;
}

/* ---------- 设备图标 ---------- */

function visualKind(device) {
  if (device.type === 'light') return 'light';
  if (device.deviceId.startsWith('door') || hasProp(device, 'open')) return 'door';
  if (device.type === 'lock') return 'lock';
  if (device.type === 'radar') return 'radar';
  if (device.type === 'camera') return 'camera';
  if (device.type === 'ac') return 'ac';
  if (device.type === 'appliance') return device.deviceId.startsWith('hood') ? 'hood' : 'fresh';
  if (device.type === 'sensor') {
    if (hasProp(device, 'alarm')) return 'smoke';
    if (hasProp(device, 'illuminance')) return 'lux';
  }
  return 'generic';
}

function iconSvg(kind) {
  switch (kind) {
    case 'light':
      return `<svg viewBox="0 0 48 48" aria-hidden="true">
        <g class="light-rays"><line x1="24" y1="2" x2="24" y2="5"/><line x1="7" y1="7" x2="9.5" y2="9.5"/><line x1="41" y1="7" x2="38.5" y2="9.5"/><line x1="2.5" y1="22" x2="5.5" y2="22"/><line x1="42.5" y1="22" x2="45.5" y2="22"/></g>
        <path class="icon-fill" d="M24 8c-6.8 0-12 4.9-12 11 0 4 2.1 7.1 4.7 9.2.9.8 1.5 1.8 1.8 2.9h11c.3-1.1.9-2.1 1.8-2.9 2.6-2.1 4.7-5.2 4.7-9.2 0-6.1-5.2-11-12-11z"/>
        <rect class="icon-fill" x="18" y="33" width="12" height="3" rx="1.5"/>
        <rect class="icon-fill" x="20" y="38" width="8" height="2.8" rx="1.4"/>
      </svg>`;
    case 'door':
      return `<svg viewBox="0 0 48 48" aria-hidden="true">
        <rect class="door-frame" x="9" y="6" width="22" height="36" rx="2.5"/>
        <rect x="12" y="9" width="16" height="30" rx="1.5" fill="#f8fafc"/>
        <path class="door-swing" d="M30 12c8 3 11 8 11 12s-3 9-11 12" fill="none"/>
        <g class="door-leaf">
          <rect class="door-panel" x="12" y="9" width="16" height="30" rx="1.5"/>
          <circle class="door-knob" cx="24.5" cy="24" r="1.8"/>
        </g>
      </svg>`;
    case 'lock':
      return `<svg viewBox="0 0 48 48" aria-hidden="true">
        <path class="lock-shackle" d="M16 22v-6a8 8 0 0 1 16 0v6" stroke-width="4" stroke-linecap="round"/>
        <rect class="lock-body" x="11" y="21" width="26" height="19" rx="4"/>
        <circle class="lock-key" cx="24" cy="29" r="2.6"/>
        <rect class="lock-key" x="22.8" y="30" width="2.4" height="5" rx="1.2"/>
      </svg>`;
    case 'radar':
      return `<svg viewBox="0 0 48 48" aria-hidden="true">
        <circle class="radar-person" cx="24" cy="17" r="4.6"/>
        <path class="radar-person" d="M15 38c0-6 4-10 9-10s9 4 9 10z"/>
        <g class="radar-waves">
          <path d="M14 15a11 11 0 0 0-4 5"/>
          <path d="M34 15a11 11 0 0 1 4 5"/>
          <path d="M11 10a17 17 0 0 0-6 8"/>
          <path d="M37 10a17 17 0 0 1 6 8"/>
        </g>
      </svg>`;
    case 'camera':
      return `<svg viewBox="0 0 48 48" aria-hidden="true">
        <rect class="cam-body" x="5" y="15" width="28" height="19" rx="4"/>
        <path class="cam-body" d="M33 21l9-4.5v16L33 28z"/>
        <circle class="cam-lens" cx="18" cy="24.5" r="5.5"/>
        <circle class="cam-lens-core" cx="18" cy="24.5" r="2.2"/>
        <circle class="rec-dot" cx="38" cy="11" r="3"/>
      </svg>`;
    case 'ac':
      return `<svg viewBox="0 0 48 48" aria-hidden="true">
        <rect class="ac-body" x="5" y="11" width="38" height="14" rx="4"/>
        <rect class="ac-vent" x="9" y="19.5" width="30" height="2.2" rx="1.1"/>
        <g class="ac-wind">
          <path d="M14 31c2 2.5-2 4.5 0 7"/>
          <path d="M24 31c2 2.5-2 4.5 0 7"/>
          <path d="M34 31c2 2.5-2 4.5 0 7"/>
        </g>
      </svg>`;
    case 'hood':
      return `<svg viewBox="0 0 48 48" aria-hidden="true">
        <path class="hood-body" d="M12 27l5-11h14l5 11z"/>
        <rect class="hood-body" x="7" y="27" width="34" height="5" rx="2.2"/>
        <g class="fan-blades">
          <path d="M24 36c0-3 2-5 4.5-5 0 3-1.5 5-4.5 5z"/>
          <path d="M24 36c0-3-2-5-4.5-5 0 3 1.5 5 4.5 5z"/>
          <path d="M24 36c3 0 5 1.5 5 4-3 0-5-1-5-4z"/>
          <circle cx="24" cy="36" r="1.6"/>
        </g>
      </svg>`;
    case 'fresh':
      return `<svg viewBox="0 0 48 48" aria-hidden="true">
        <rect class="fresh-body" x="6" y="9" width="36" height="30" rx="6"/>
        <g class="fresh-wind">
          <path d="M13 18h18a4 4 0 1 0-4-4"/>
          <path d="M13 24h22a4 4 0 1 1-4 4"/>
          <path d="M13 31h14"/>
        </g>
      </svg>`;
    case 'smoke':
      return `<svg viewBox="0 0 48 48" aria-hidden="true">
        <circle class="smoke-ring" cx="24" cy="24" r="19"/>
        <circle class="smoke-body" cx="24" cy="24" r="15"/>
        <circle class="smoke-center" cx="24" cy="24" r="4.5"/>
      </svg>`;
    case 'lux':
      return `<svg viewBox="0 0 48 48" aria-hidden="true">
        <g class="sun-rays">
          <line x1="24" y1="4" x2="24" y2="9"/>
          <line x1="24" y1="39" x2="24" y2="44"/>
          <line x1="4" y1="24" x2="9" y2="24"/>
          <line x1="39" y1="24" x2="44" y2="24"/>
          <line x1="9.5" y1="9.5" x2="13" y2="13"/>
          <line x1="35" y1="35" x2="38.5" y2="38.5"/>
          <line x1="38.5" y1="9.5" x2="35" y2="13"/>
          <line x1="13" y1="35" x2="9.5" y2="38.5"/>
        </g>
        <circle class="sun-core" cx="24" cy="24" r="9"/>
      </svg>`;
    default:
      return `<svg viewBox="0 0 48 48" aria-hidden="true">
        <rect class="generic-body" x="9" y="9" width="30" height="30" rx="8"/>
        <circle class="generic-dot" cx="24" cy="24" r="5"/>
      </svg>`;
  }
}

function isDeviceActive(device) {
  const vals = valuesOf(device);
  switch (visualKind(device)) {
    case 'light':
    case 'camera':
    case 'ac':
    case 'hood':
    case 'fresh':
      return vals.switch === true;
    case 'door':
      return vals.open === true;
    case 'radar':
      return vals.presence === true;
    case 'smoke':
      return vals.alarm === true;
    default:
      return vals.switch === true;
  }
}

function deviceSummary(device) {
  const vals = valuesOf(device);
  const unit = (name) => getProp(device, name)?.unit ?? '';
  switch (visualKind(device)) {
    case 'light':
      return `${vals.switch ? '开' : '关'}${vals.brightness !== undefined ? ` · 亮度 ${vals.brightness}${unit('brightness') || '%'}` : ''}`;
    case 'door':
      return vals.open ? '门已打开' : '门已关闭';
    case 'lock':
      return vals.locked ? '已上锁' : '已解锁';
    case 'radar':
      return vals.presence ? '检测到有人' : '无人';
    case 'camera':
      return vals.switch ? '摄像头开启（采集画面）' : '摄像头关闭';
    case 'ac':
      return vals.switch ? `空调运行中${vals.temperature !== undefined ? ` · ${vals.temperature}${unit('temperature') || '℃'}` : ''}` : `空调关闭${vals.temperature !== undefined ? ` · ${vals.temperature}${unit('temperature') || '℃'}` : ''}`;
    case 'hood':
      return vals.switch ? `油烟机运行中${vals.speed !== undefined ? ` · ${vals.speed} ${unit('speed') || '档'}` : ''}` : '油烟机关闭';
    case 'fresh':
      return vals.switch ? '新风运行中' : '新风关闭';
    case 'smoke':
      return vals.alarm ? '烟雾报警！' : '正常';
    case 'lux':
      return `照度 ${vals.illuminance ?? '—'} ${unit('illuminance') || 'lux'}`;
    default: {
      const parts = [];
      for (const [name, value] of Object.entries(vals)) parts.push(`${PROP_LABEL[name] ?? name} ${formatPropValue(name, value, getProp(device, name))}`);
      return parts.join(' · ') || '—';
    }
  }
}

function tileStateText(device) {
  const vals = valuesOf(device);
  switch (visualKind(device)) {
    case 'light':
      return `${vals.switch ? '开' : '关'}${vals.brightness !== undefined ? ` · ${vals.brightness}%` : ''}`;
    case 'door':
      return vals.open ? '已打开' : '已关闭';
    case 'lock':
      return vals.locked ? '已上锁' : '已解锁';
    case 'radar':
      return vals.presence ? '有人' : '无人';
    case 'camera':
      return vals.switch ? '拍摄中' : '已关闭';
    case 'ac':
      return vals.switch ? `运行中 · ${vals.temperature}℃` : '已关闭';
    case 'hood':
      return vals.switch ? `运行中 · ${vals.speed ?? 0} 档` : '已关闭';
    case 'fresh':
      return vals.switch ? '运行中' : '已关闭';
    case 'smoke':
      return vals.alarm ? '烟雾报警！' : '正常';
    case 'lux':
      return `${vals.illuminance ?? '—'} lux`;
    default:
      return deviceSummary(device);
  }
}

/* ---------- 与中枢的通信 ---------- */

async function request(path, options = {}) {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), 8000);
  let response;
  try {
    response = await fetch(`/api${path}`, { ...options, signal: controller.signal });
  } catch (error) {
    throw new Error(error?.name === 'AbortError' ? '请求超时' : '无法连接模拟器服务器，请确认 server.mjs 正在运行');
  } finally {
    clearTimeout(timer);
  }
  let data = null;
  try {
    data = await response.json();
  } catch {
    data = null;
  }
  if (!response.ok || !data || data.ok === false) {
    throw new Error(data?.message || data?.error || `HTTP ${response.status}`);
  }
  return data;
}

function apiGet(path) {
  return request(path);
}

function apiPost(path, body) {
  return request(path, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body) });
}

/* ---------- 提示 ---------- */

function toast(message, kind = 'info') {
  const host = $('#toasts');
  const item = document.createElement('div');
  item.className = `toast toast-${kind}`;
  item.textContent = message;
  host.appendChild(item);
  setTimeout(() => item.remove(), 3200);
}

/* ---------- 本地待确认标记 ---------- */

function pendingKey(deviceId, name) {
  return `${deviceId}.${name}`;
}

function markPending(key, ms = 1400) {
  if (app.pending.has(key)) clearTimeout(app.pending.get(key));
  app.pending.set(
    key,
    setTimeout(() => app.pending.delete(key), ms),
  );
}

function isPending(key) {
  return app.pending.has(key);
}

/* ---------- 设备操作 ---------- */

async function postState(deviceId, values) {
  try {
    await apiPost('/device/state', { deviceId, values });
    refreshNow();
  } catch (error) {
    toast(error.message, 'error');
    refreshNow();
  }
}

async function postEvent(deviceId, name, params) {
  try {
    const body = { deviceId, name };
    if (params && Object.keys(params).length > 0) body.params = params;
    await apiPost('/device/event', body);
    toast(`已上报事件 ${name}`, 'success');
    refreshNow();
  } catch (error) {
    toast(error.message, 'error');
    refreshNow();
  }
}

async function toggleOnline(deviceId) {
  const device = app.state?.devices.find((item) => item.deviceId === deviceId);
  const next = !(device?.online ?? true);
  try {
    await apiPost('/device/online', { deviceId, online: next });
    toast(next ? '设备已上线' : '设备已离线', 'info');
    refreshNow();
  } catch (error) {
    toast(error.message, 'error');
    refreshNow();
  }
}

/* ---------- 左侧：设备卡片 ---------- */

function deviceSignature(state) {
  return JSON.stringify({
    rooms: orderedRooms(state),
    devices: state.devices.map((device) => [
      device.deviceId,
      device.name,
      device.type,
      device.room,
      device.capability.properties.map((property) => [property.name, property.type, property.unit ?? '', property.min ?? '', property.max ?? '', property.values ?? '']),
      device.capability.events.map((event) => [event.name, event.params]),
    ]),
  });
}

function buildDeviceCard(device) {
  const kind = visualKind(device);
  const root = document.createElement('div');
  root.className = 'device-card';
  root.dataset.deviceId = device.deviceId;

  const top = document.createElement('div');
  top.className = 'device-top';
  top.innerHTML = `
    <div class="device-icon">${iconSvg(kind)}</div>
    <div class="device-title">
      <div class="device-name">${esc(device.name)}</div>
      <div class="device-id">${esc(device.deviceId)} · ${esc(device.type)}</div>
    </div>
    <button class="online-toggle" type="button" aria-label="${esc(device.name)} 在线状态" title="点击模拟设备离线或上线">在线</button>`;
  root.appendChild(top);

  const onlineBtn = top.querySelector('.online-toggle');
  onlineBtn.addEventListener('click', () => toggleOnline(device.deviceId));

  const summary = document.createElement('div');
  summary.className = 'device-summary';
  root.appendChild(summary);

  const propsHost = document.createElement('div');
  propsHost.className = 'device-props';
  const controls = new Map();

  for (const property of device.capability.properties) {
    const row = document.createElement('div');
    row.className = 'prop-row';

    const label = document.createElement('span');
    label.className = 'prop-label';
    label.textContent = PROP_LABEL[property.name] ?? property.name;
    label.title = property.name;
    row.appendChild(label);

    const control = { kind: property.type, prop: property, input: null, valueEl: null };

    if (property.type === 'boolean') {
      const wrap = document.createElement('label');
      wrap.className = 'switch';
      const input = document.createElement('input');
      input.type = 'checkbox';
      input.dataset.prop = property.name;
      input.setAttribute('aria-label', `${device.name} ${PROP_LABEL[property.name] ?? property.name}`);
      const track = document.createElement('span');
      track.className = 'switch-track';
      wrap.append(input, track);
      row.appendChild(wrap);
      control.input = input;
      input.addEventListener('change', () => {
        markPending(pendingKey(device.deviceId, property.name));
        // 立即更新本卡片的摘要，等下一次轮询确认
        updateDeviceCard(app.deviceViews.get(device.deviceId), { ...device, state: { ...device.state, [property.name]: { value: input.checked } } });
        postState(device.deviceId, { [property.name]: input.checked });
      });
    } else if (property.type === 'number') {
      const input = document.createElement('input');
      input.type = 'range';
      input.className = 'prop-range';
      input.dataset.prop = property.name;
      input.setAttribute('aria-label', `${device.name} ${PROP_LABEL[property.name] ?? property.name}`);
      input.min = String(property.min ?? 0);
      input.max = String(property.max ?? 100);
      input.step = String(rangeStep(property));
      row.appendChild(input);
      control.input = input;
      input.addEventListener('input', () => {
        if (control.valueEl) control.valueEl.textContent = formatPropValue(property.name, Number(input.value), property);
      });
      input.addEventListener('change', () => {
        markPending(pendingKey(device.deviceId, property.name));
        postState(device.deviceId, { [property.name]: Number(input.value) });
      });
    } else {
      const select = document.createElement('select');
      select.className = 'prop-select';
      select.dataset.prop = property.name;
      select.innerHTML = (property.values ?? []).map((value) => `<option value="${esc(value)}">${esc(value)}</option>`).join('');
      row.appendChild(select);
      control.input = select;
      select.addEventListener('change', () => {
        markPending(pendingKey(device.deviceId, property.name));
        postState(device.deviceId, { [property.name]: select.value });
      });
    }

    const valueEl = document.createElement('span');
    valueEl.className = 'prop-value';
    row.appendChild(valueEl);
    control.valueEl = valueEl;

    controls.set(property.name, control);
    propsHost.appendChild(row);
  }

  if (device.capability.properties.length > 0) root.appendChild(propsHost);

  const eventsHost = document.createElement('div');
  eventsHost.className = 'device-events';
  for (const eventDef of device.capability.events) {
    const paramInputs = [];
    if (eventDef.params.length > 0) {
      const paramsRow = document.createElement('div');
      paramsRow.className = 'event-params';
      for (const param of eventDef.params) {
        const input = document.createElement('input');
        input.placeholder = `${param.name}（${param.type}${param.required ? '，必填' : ''}）`;
        if (param.type === 'number') input.type = 'number';
        paramsRow.appendChild(input);
        paramInputs.push({ def: param, input });
      }
      eventsHost.appendChild(paramsRow);
    }
    const button = document.createElement('button');
    button.type = 'button';
    button.className = 'btn btn-event';
    button.textContent = `⚡ 触发事件 · ${EVENT_LABEL[eventDef.name] ?? eventDef.name}（${eventDef.name}）`;
    button.addEventListener('click', () => {
      const params = {};
      for (const { def, input } of paramInputs) {
        const raw = input.value.trim();
        if (raw === '') {
          if (def.required) {
            toast(`事件参数 ${def.name} 是必填项`, 'error');
            return;
          }
          continue;
        }
        if (def.type === 'number') {
          const num = Number(raw);
          if (!Number.isFinite(num)) {
            toast(`事件参数 ${def.name} 应为数值`, 'error');
            return;
          }
          params[def.name] = num;
        } else if (def.type === 'boolean') {
          if (raw !== 'true' && raw !== 'false') {
            toast(`事件参数 ${def.name} 应为 true 或 false`, 'error');
            return;
          }
          params[def.name] = raw === 'true';
        } else {
          params[def.name] = input.value;
        }
      }
      postEvent(device.deviceId, eventDef.name, params);
    });
    eventsHost.appendChild(button);
  }
  root.appendChild(eventsHost);

  const view = { device, root, onlineBtn, summary, controls };
  app.deviceViews.set(device.deviceId, view);
  updateDeviceCard(view, device);
  return root;
}

function updateDeviceCard(view, device) {
  if (!view) return;
  view.device = device;
  view.root.classList.toggle('is-offline', !device.online);
  view.root.classList.toggle('is-on', isDeviceActive(device));
  view.onlineBtn.textContent = device.online ? '在线' : '离线';
  view.onlineBtn.classList.toggle('is-on', device.online);
  view.onlineBtn.classList.toggle('is-off', !device.online);
  view.summary.textContent = deviceSummary(device);

  for (const property of device.capability.properties) {
    const control = view.controls.get(property.name);
    if (!control) continue;
    const record = device.state?.[property.name];
    const value = record ? record.value : undefined;
    const text = formatPropValue(property.name, value, property);
    if (control.valueEl.textContent !== text) control.valueEl.textContent = text;
    if (isPending(pendingKey(device.deviceId, property.name)) || document.activeElement === control.input) continue;
    if (control.kind === 'boolean') control.input.checked = Boolean(value);
    else if (control.kind === 'number') {
      if (value !== undefined) control.input.value = String(value);
    } else control.input.value = String(value ?? '');
  }
}

function buildDevices(state) {
  const host = $('#devices');
  host.innerHTML = '';
  app.deviceViews.clear();
  if (state.devices.length === 0) {
    host.innerHTML = '<div class="empty">没有登记的设备</div>';
    return;
  }
  for (const room of orderedRooms(state)) {
    const list = state.devices.filter((device) => device.room === room);
    if (list.length === 0) continue;
    const section = document.createElement('div');
    section.className = 'device-room';
    section.innerHTML = `<div class="device-room-head"><span class="room-chip">${esc(roomName(room))}</span><span class="device-room-count">${list.length} 台</span></div><div class="device-cards"></div>`;
    const cardsHost = section.querySelector('.device-cards');
    for (const device of list) cardsHost.appendChild(buildDeviceCard(device));
    host.appendChild(section);
  }
}

/* ---------- 右侧：房间平面图 ---------- */

function floorSignature(state) {
  return JSON.stringify({
    rooms: orderedRooms(state),
    devices: state.devices.map((device) => [device.deviceId, device.name, device.type, device.room]),
  });
}

function buildFloorplan(state) {
  const host = $('#floorplan');
  host.innerHTML = '';
  app.floorView = { rooms: new Map() };
  const rooms = orderedRooms(state);
  if (rooms.length === 0) {
    host.innerHTML = '<div class="empty">没有可显示的房间</div>';
    app.floorSig = floorSignature(state);
    return;
  }
  const known = rooms.every((room) => ROOM_ORDER.includes(room));
  const grid = document.createElement('div');
  grid.className = `floorplan-grid${known ? '' : ' custom'}`;

  for (const room of rooms) {
    const devices = state.devices.filter((device) => device.room === room);
    const roomEl = document.createElement('div');
    roomEl.className = 'room';
    roomEl.dataset.room = room;
    roomEl.innerHTML = `
      <div class="room-glow"></div>
      <div class="room-head">
        <div class="room-title"><span class="room-name">${esc(roomName(room))}</span><span class="room-sub">${esc(room)}</span></div>
        <div class="room-badges"></div>
      </div>
      <div class="room-floor"><div class="room-tiles"></div></div>`;

    const tilesHost = roomEl.querySelector('.room-tiles');
    const tiles = new Map();
    for (const device of devices) {
      const kind = visualKind(device);
      const tile = document.createElement('div');
      tile.className = `tile tile-${kind}`;
      tile.dataset.deviceId = device.deviceId;
      tile.title = `${device.name}（${device.deviceId}）`;
      tile.innerHTML = `
        <div class="tile-visual">${iconSvg(kind)}</div>
        <div class="tile-name">${esc(device.name)}</div>
        <div class="tile-state"></div>
        <div class="tile-offline">离线</div>`;
      tile.addEventListener('click', () => focusDevice(device.deviceId));
      tilesHost.appendChild(tile);
      tiles.set(device.deviceId, { root: tile, stateEl: tile.querySelector('.tile-state') });
    }

    grid.appendChild(roomEl);
    app.floorView.rooms.set(room, {
      root: roomEl,
      glow: roomEl.querySelector('.room-glow'),
      badges: roomEl.querySelector('.room-badges'),
      badgesSig: '',
      tiles,
    });
  }

  host.appendChild(grid);
  app.floorSig = floorSignature(state);
}

function updateFloorplan(state) {
  if (!app.floorView) return;
  const signals = new Map(state.signals.map((entry) => [entry.key, entry]));

  for (const [room, view] of app.floorView.rooms) {
    const devices = state.devices.filter((device) => device.room === room);

    // 房间灯光：取房间内亮着的灯的最大亮度
    let lightLevel = 0;
    for (const device of devices) {
      if (visualKind(device) !== 'light') continue;
      const vals = valuesOf(device);
      if (vals.switch !== true) continue;
      const brightness = typeof vals.brightness === 'number' ? vals.brightness : 100;
      lightLevel = Math.max(lightLevel, Math.max(0.12, Math.min(1, brightness / 100)));
    }
    view.root.classList.toggle('lit', lightLevel > 0);
    view.glow.style.opacity = lightLevel > 0 ? String(0.18 + 0.46 * lightLevel) : '0';

    // 房间级信号徽标
    const badges = [];
    const presence = signals.get(`room.${room}.presence`);
    if (presence) badges.push({ cls: `badge-presence${presence.value === '有人' ? ' on' : ''}`, text: `👤 ${presence.value}` });
    const activity = signals.get(`room.${room}.activity`);
    if (activity) badges.push({ cls: 'badge-activity', text: `活动：${activity.value}` });
    const lux = signals.get(`room.${room}.illuminance`);
    if (lux && typeof lux.value === 'number') badges.push({ cls: 'badge-lux', text: `☀ ${lux.value} lux` });
    const badgesSig = JSON.stringify(badges);
    if (badgesSig !== view.badgesSig) {
      view.badgesSig = badgesSig;
      view.badges.innerHTML = badges.map((badge) => `<span class="badge ${badge.cls}">${esc(badge.text)}</span>`).join('');
    }

    for (const device of devices) {
      const tile = view.tiles.get(device.deviceId);
      if (!tile) continue;
      const vals = valuesOf(device);
      const kind = visualKind(device);
      const root = tile.root;

      root.classList.toggle('is-offline', !device.online);
      switch (kind) {
        case 'light':
          root.classList.toggle('is-on', vals.switch === true);
          break;
        case 'door':
          root.classList.toggle('is-open', vals.open === true);
          break;
        case 'lock':
          root.classList.toggle('is-unlocked', vals.locked === false);
          break;
        case 'radar':
          root.classList.toggle('is-on', vals.presence === true);
          break;
        case 'smoke':
          root.classList.toggle('is-alarm', vals.alarm === true);
          break;
        case 'lux':
          root.classList.toggle('is-bright', typeof vals.illuminance === 'number' && vals.illuminance >= 100);
          break;
        case 'camera':
        case 'ac':
        case 'hood':
        case 'fresh':
          root.classList.toggle('is-on', vals.switch === true);
          break;
        default:
          root.classList.toggle('is-on', vals.switch === true);
          break;
      }

      const text = tileStateText(device);
      if (tile.stateEl.textContent !== text) tile.stateEl.textContent = text;
    }
  }
}

function focusDevice(deviceId) {
  const card = document.querySelector(`.device-card[data-device-id="${CSS.escape(deviceId)}"]`);
  if (!card) return;
  card.scrollIntoView({ behavior: 'smooth', block: 'center' });
  card.classList.remove('flash');
  void card.offsetWidth;
  card.classList.add('flash');
  setTimeout(() => card.classList.remove('flash'), 1200);
}

/* ---------- 左侧：信号 ---------- */

async function setActivity(room, value) {
  const key = `room.${room}.activity`;
  if (value === '') {
    try {
      await apiPost('/signal/delete', { key });
      toast(`已清除 ${key}`, 'info');
    } catch (error) {
      toast(error.message, 'error');
    }
    refreshNow();
    return;
  }
  markPending(`signal.${key}`);
  try {
    await apiPost('/signal', { key, value, ttlMs: ACTIVITY_TTL_MS });
    toast(`已写入 ${key} = ${value}`, 'success');
  } catch (error) {
    toast(error.message, 'error');
  }
  refreshNow();
}

function renderActivityEditor(state, signals) {
  const rooms = orderedRooms(state);
  const roomsSig = rooms.join('|');
  if (roomsSig !== app.activityRoomsSig) {
    app.activityRoomsSig = roomsSig;
    app.activityViews.clear();
    const host = $('#activity-editor');
    host.innerHTML = '';
    for (const room of rooms) {
      const row = document.createElement('div');
      row.className = 'activity-row';
      row.dataset.room = room;
      const label = document.createElement('span');
      label.className = 'activity-room';
      label.textContent = roomName(room);
      const select = document.createElement('select');
      select.className = 'activity-select';
      select.dataset.room = room;
      select.setAttribute('aria-label', `${roomName(room)} 活动信号`);
      select.innerHTML = '<option value="">— 未设置 —</option>' + ACTIVITIES.map((item) => `<option value="${esc(item)}">${esc(item)}</option>`).join('');
      const current = document.createElement('span');
      current.className = 'activity-current';
      select.addEventListener('change', () => setActivity(room, select.value));
      row.append(label, select, current);
      host.appendChild(row);
      app.activityViews.set(room, { select, current });
    }
  }

  for (const [room, view] of app.activityViews) {
    const entry = signals.get(`room.${room}.activity`);
    const value = entry ? String(entry.value) : '';
    view.current.textContent = entry ? `来源：${SOURCE_LABEL[entry.source] ?? entry.source}` : '未知';
    view.current.title = entry ? `${JSON.stringify(entry.value)}，来源 ${SOURCE_LABEL[entry.source] ?? entry.source}` : '情境表中没有活动信号';
    if (!isPending(`signal.room.${room}.activity`) && document.activeElement !== view.select) {
      view.select.value = ACTIVITIES.includes(value) ? value : '';
    }
  }
}

function renderSignals(state) {
  const signals = new Map(state.signals.map((entry) => [entry.key, entry]));

  // 信号名候选
  const keys = new Set(state.signals.map((entry) => entry.key));
  for (const room of orderedRooms(state)) keys.add(`room.${room}.activity`);
  keys.add('home.mode');
  keys.add('home.vulnerable');
  const keysSig = [...keys].sort().join('|');
  if (keysSig !== app.signalKeysSig) {
    app.signalKeysSig = keysSig;
    $('#signal-key-list').innerHTML = [...keys]
      .sort()
      .map((key) => `<option value="${esc(key)}"></option>`)
      .join('');
  }

  renderActivityEditor(state, signals);

  const filter = app.filter.trim().toLowerCase();
  const rows = state.signals.filter((entry) => {
    if (!filter) return true;
    return (
      entry.key.toLowerCase().includes(filter) ||
      String(entry.value).toLowerCase().includes(filter) ||
      (SOURCE_LABEL[entry.source] ?? entry.source).toLowerCase().includes(filter)
    );
  });

  const sig = JSON.stringify([
    filter,
    rows.length,
    state.signals.length,
    rows.map((entry) => [entry.key, entry.value, entry.source, entry.updatedAt, entry.ttl ?? null]),
  ]);
  if (sig === app.signalSig) return;
  app.signalSig = sig;

  $('#signal-count').textContent = rows.length === state.signals.length ? `${state.signals.length} 条` : `${rows.length}/${state.signals.length} 条`;
  const host = $('#signals');
  if (rows.length === 0) {
    host.innerHTML = `<div class="empty">${state.signals.length === 0 ? '暂无信号' : '没有匹配的信号'}</div>`;
    return;
  }
  host.innerHTML = rows
    .map((entry) => {
      const source = SOURCE_LABEL[entry.source] ?? entry.source;
      const ttl = entry.ttl == null ? '不限' : durationText(entry.ttl);
      return `<div class="signal-row${entry.source === 'simulator' ? ' is-simulator' : ''}" data-key="${esc(entry.key)}" title="点击把信号名和值填入上方表单">
        <div class="signal-main">
          <span class="signal-key">${esc(entry.key)}</span>
          <span class="signal-value">${esc(formatSignalValue(entry.value))}</span>
        </div>
        <div class="signal-meta">
          <span class="source-badge source-${esc(entry.source)}">${esc(source)}</span>
          <span class="signal-ttl" title="有效期">${esc(ttl)}</span>
          <span class="signal-time" title="最近确认时间">${esc(clockText(entry.updatedAt + app.clockOffset))}</span>
          <button class="signal-del" type="button" data-del="${esc(entry.key)}" title="删除这个信号">×</button>
        </div>
      </div>`;
    })
    .join('');
}

function renderRules(state) {
  const wrap = $('#rules-wrap');
  const rules = state.rules ?? [];
  wrap.classList.toggle('hidden', rules.length === 0);
  const sig = JSON.stringify(rules.map((rule) => [rule.key, rule.name, rule.value, rule.since, rule.holdMs, rule.all]));
  if (sig === app.rulesSig) return;
  app.rulesSig = sig;
  $('#rules').innerHTML = rules
    .map((rule) => {
      const conds = (rule.all ?? []).map((cond) => `${cond.key} ${cond.op} ${formatSignalValue(cond.value)}`).join(' 且 ');
      const hold = rule.holdMs > 0 ? ` · 保持 ${durationText(rule.holdMs)}` : '';
      return `<div class="rule-row">
        <div class="rule-top">
          <div><div class="rule-name">${esc(rule.name)}</div><div class="rule-key">${esc(rule.key)}</div></div>
          <span class="rule-value ${rule.value ? 'is-true' : 'is-false'}">${rule.value ? 'true' : 'false'}</span>
        </div>
        <div class="rule-cond">${esc(conds + hold)}</div>
      </div>`;
    })
    .join('');
}

async function onSignalSubmit(event) {
  event.preventDefault();
  const key = $('#signal-key').value.trim();
  const rawValue = $('#signal-value').value;
  if (!key) return;
  const value = parseSignalValue(rawValue);
  const ttlSeconds = Number($('#signal-ttl').value || 0);
  if (!Number.isFinite(ttlSeconds) || ttlSeconds < 0) {
    toast('有效期应是不小于 0 的秒数', 'error');
    return;
  }
  const payload = { key, value };
  if (ttlSeconds > 0) payload.ttlMs = Math.round(ttlSeconds * 1000);
  try {
    const result = await apiPost('/signal', payload);
    toast(result.changed ? `已写入 ${key} = ${formatSignalValue(value)}` : `${key} 的值没有变化（已刷新有效期）`, 'success');
    refreshNow();
  } catch (error) {
    toast(error.message, 'error');
  }
}

async function onSignalListClick(event) {
  const del = event.target.closest('.signal-del');
  if (del) {
    event.stopPropagation();
    const key = del.dataset.del;
    try {
      await apiPost('/signal/delete', { key });
      toast(`已删除信号 ${key}`, 'info');
      refreshNow();
    } catch (error) {
      toast(error.message, 'error');
    }
    return;
  }
  const row = event.target.closest('.signal-row');
  if (!row) return;
  const key = row.dataset.key;
  $('#signal-key').value = key;
  const entry = app.state?.signals.find((item) => item.key === key);
  if (entry) {
    $('#signal-value').value = formatSignalValue(entry.value);
    $('#signal-ttl').value = entry.ttl != null ? String(Math.max(1, Math.round(entry.ttl / 1000))) : '0';
  }
  $('#signal-value').focus();
}

/* ---------- 事件日志 ---------- */

function eventRow(event) {
  const row = document.createElement('div');
  row.className = `event-row origin-${event.origin === 'hub' ? 'hub' : 'external'}${event.kind === 'event' ? ' kind-event' : ''}`;
  const device = app.state?.devices.find((item) => item.deviceId === event.deviceId);
  const deviceName = device?.name ?? event.deviceId;

  let descHtml;
  if (event.kind === 'state') {
    const prop = device ? getProp(device, event.name) : undefined;
    const label = PROP_LABEL[event.name] ?? event.name;
    descHtml = `${esc(label)} <span class="arrow">→</span> <span class="to">${esc(formatPropValue(event.name, event.value, prop))}</span> <span class="arrow">（原 ${esc(formatPropValue(event.name, event.prev, prop))}）</span>`;
  } else {
    const label = EVENT_LABEL[event.name] ?? event.name;
    const params = event.params && Object.keys(event.params).length > 0 ? ` ${JSON.stringify(event.params)}` : '';
    descHtml = `触发事件 <span class="to">${esc(label)}（${esc(event.name)}）</span>${esc(params)}`;
  }

  row.innerHTML = `
    <span class="event-time">${esc(clockText(event.ts + app.clockOffset))}</span>
    <span class="event-device" title="${esc(event.deviceId)}">${esc(deviceName)}</span>
    <span class="event-desc">${descHtml}</span>
    <span class="event-origin">${event.origin === 'hub' ? '中枢' : '设备侧'}</span>`;
  return row;
}

function syncEvents(events) {
  const host = $('#events');
  let appended = 0;
  for (const event of events ?? []) {
    const key = `${event.id}|${event.ts}|${event.deviceId}|${event.kind}|${event.name}`;
    if (app.seenEvents.has(key)) continue;
    app.seenEvents.add(key);
    const empty = host.querySelector('.empty');
    if (empty) empty.remove();
    host.appendChild(eventRow(event));
    appended += 1;
    app.eventCount += 1;
  }
  if (appended > 0) {
    while (host.children.length > 200) host.removeChild(host.firstElementChild);
    host.scrollTop = host.scrollHeight;
    $('#event-count').textContent = `${app.eventCount} 条`;
  }
}

/* ---------- 状态应用与轮询 ---------- */

function applyState(state) {
  app.clockOffset = state.now - Date.now();
  app.state = state;

  const nextDeviceSig = deviceSignature(state);
  if (nextDeviceSig !== app.deviceSig) {
    app.deviceSig = nextDeviceSig;
    buildDevices(state);
  }
  for (const device of state.devices) {
    const view = app.deviceViews.get(device.deviceId);
    if (view) updateDeviceCard(view, device);
  }

  const nextFloorSig = floorSignature(state);
  if (nextFloorSig !== app.floorSig || !app.floorView) buildFloorplan(state);
  updateFloorplan(state);

  renderSignals(state);
  renderRules(state);
  syncEvents(state.events);
}

function setConnection(ok, state, message) {
  const conn = $('#conn');
  const text = $('#conn-text');
  const banner = $('#banner');
  conn.classList.remove('conn-ok', 'conn-wait', 'conn-bad');
  if (ok) {
    conn.classList.add('conn-ok');
    text.textContent = `已连接 hub-core${state?.hub?.version ? ` v${state.hub.version}` : ''}`;
    banner.classList.add('hidden');
    banner.textContent = '';
    if (app.hadError) toast('已重新连接中枢服务', 'success');
  } else {
    conn.classList.add('conn-bad');
    text.textContent = '未连接中枢服务';
    banner.classList.remove('hidden');
    banner.textContent = message || '无法连接中枢服务';
  }
  app.hadError = !ok;
  app.connected = ok;
}

async function pollOnce() {
  app.pollBusy = true;
  try {
    const state = await apiGet('/state');
    applyState(state);
    setConnection(true, state);
  } catch (error) {
    setConnection(false, null, error?.message || String(error));
  } finally {
    app.pollBusy = false;
  }
  if (app.pollAgain) {
    app.pollAgain = false;
    pollLoop();
  } else {
    app.pollTimer = setTimeout(pollLoop, app.connected ? POLL_INTERVAL_MS : 1500);
  }
}

function pollLoop() {
  if (app.pollBusy) {
    app.pollAgain = true;
    return;
  }
  pollOnce();
}

function refreshNow() {
  if (app.pollTimer) {
    clearTimeout(app.pollTimer);
    app.pollTimer = null;
  }
  if (app.pollBusy) {
    app.pollAgain = true;
    return;
  }
  pollLoop();
}

/* ---------- Agent 对话 ---------- */

const CHAT_STORAGE_KEY = 'smarthome-simulator-chat-v1';
const CHAT_MAX_MESSAGES = 60;
const CHAT_EMPTY_HTML = '<div class="chat-empty">输入一句话，例如“把书房灯打开”。<br />Agent 通过中枢工具控制设备，右侧房间和左侧开关会同步变化。</div>';

function saveChatHistory() {
  try {
    localStorage.setItem(CHAT_STORAGE_KEY, JSON.stringify(app.chatMessages.slice(-CHAT_MAX_MESSAGES)));
  } catch {
    /* 浏览器的本地存储不可用时只保留在页面上 */
  }
}

/** 把 Agent 回复里的简单 Markdown 显示得好看一些；先转义，保证不会注入 HTML */
function renderChatText(text) {
  return esc(text)
    .replace(/\*\*(.+?)\*\*/g, '<strong>$1</strong>')
    .replace(/`([^`\n]+)`/g, '<code>$1</code>')
    .replace(/^#{1,6}\s+(.+)$/gm, '<span class="md-heading">$1</span>');
}

function appendChatMessage(role, text, options = {}) {
  const host = $('#chat-messages');
  const empty = host.querySelector('.chat-empty');
  if (empty) empty.remove();
  const item = document.createElement('div');
  item.className = `chat-msg ${role}${options.pending ? ' pending' : ''}`;
  const time = options.time ?? Date.now();
  if (options.pending) {
    item.textContent = text;
  } else {
    item.innerHTML = renderChatText(text);
    const stamp = document.createElement('span');
    stamp.className = 'msg-time';
    stamp.textContent = clockText(time);
    item.appendChild(stamp);
    if (options.save !== false) {
      app.chatMessages.push({ role, text, time });
      if (app.chatMessages.length > CHAT_MAX_MESSAGES) app.chatMessages.splice(0, app.chatMessages.length - CHAT_MAX_MESSAGES);
      saveChatHistory();
    }
  }
  host.appendChild(item);
  host.scrollTop = host.scrollHeight;
  return item;
}

function loadChatHistory() {
  let list = [];
  try {
    const raw = localStorage.getItem(CHAT_STORAGE_KEY);
    if (raw) list = JSON.parse(raw);
  } catch {
    list = [];
  }
  if (!Array.isArray(list)) return;
  for (const entry of list) {
    if (!entry || typeof entry.text !== 'string') continue;
    const role = ['user', 'assistant', 'error', 'system'].includes(entry.role) ? entry.role : 'assistant';
    const time = typeof entry.time === 'number' ? entry.time : Date.now();
    appendChatMessage(role, entry.text, { time, save: false });
    app.chatMessages.push({ role, text: entry.text, time });
  }
}

function setChatBusy(busy) {
  const input = $('#chat-input');
  const send = $('#chat-send');
  const status = $('#chat-status');
  app.chatBusy = busy;
  send.textContent = busy ? '取消' : '发送';
  send.classList.toggle('btn-danger', busy);
  send.classList.toggle('btn-primary', !busy);
  status.classList.toggle('is-busy', busy);
  input.disabled = false;
  if (busy) {
    app.chatStartedAt = Date.now();
    status.textContent = 'Agent 正在思考… 0s';
    if (app.chatTimer) clearInterval(app.chatTimer);
    app.chatTimer = setInterval(() => {
      if (!app.chatBusy) return;
      const seconds = Math.floor((Date.now() - app.chatStartedAt) / 1000);
      $('#chat-status').textContent = `Agent 正在思考… ${seconds}s`;
    }, 1000);
  } else {
    if (app.chatTimer) clearInterval(app.chatTimer);
    app.chatTimer = null;
    status.textContent = '通过 hub-core /message 对话';
    input.focus();
  }
}

function autoResizeChatInput() {
  const input = $('#chat-input');
  input.style.height = 'auto';
  input.style.height = `${Math.min(Math.max(input.scrollHeight + 2, 34), 88)}px`;
}

async function sendChat() {
  if (app.chatBusy) return;
  const input = $('#chat-input');
  const text = input.value.trim();
  if (!text) return;
  appendChatMessage('user', text);
  input.value = '';
  autoResizeChatInput();
  const pending = appendChatMessage('assistant', '正在思考…', { pending: true });
  setChatBusy(true);
  try {
    const response = await fetch('/api/chat', {
      method: 'POST',
      headers: { 'content-type': 'application/json' },
      body: JSON.stringify({ text, identity: { source: 'panel', memberId: 'owner' } }),
    });
    let data = null;
    try {
      data = await response.json();
    } catch {
      data = null;
    }
    pending.remove();
    if (response.ok && data?.ok === true) {
      appendChatMessage('assistant', String(data.reply ?? ''));
    } else if (data?.error === '已取消') {
      appendChatMessage('system', '已取消这一轮对话');
    } else {
      appendChatMessage('error', `请求失败：${data?.error || data?.message || `HTTP ${response.status}`}`);
    }
  } catch (error) {
    pending.remove();
    appendChatMessage('error', `无法连接中枢服务：${error?.message || String(error)}`);
  } finally {
    setChatBusy(false);
    refreshNow();
  }
}

async function cancelChat() {
  if (!app.chatBusy) return;
  if (app.chatTimer) {
    clearInterval(app.chatTimer);
    app.chatTimer = null;
  }
  $('#chat-status').textContent = '正在取消…';
  try {
    await fetch('/api/chat/cancel', { method: 'POST', headers: { 'content-type': 'application/json' }, body: '{}' });
  } catch (error) {
    toast(`取消请求失败：${error?.message || String(error)}`, 'error');
  }
}

function onChatKeyDown(event) {
  if (event.key !== 'Enter' || event.shiftKey || event.isComposing || event.keyCode === 229) return;
  event.preventDefault();
  if (!app.chatBusy) sendChat();
}

function clearChat() {
  app.chatMessages = [];
  try {
    localStorage.removeItem(CHAT_STORAGE_KEY);
  } catch {
    /* 忽略 */
  }
  $('#chat-messages').innerHTML = CHAT_EMPTY_HTML;
}

/* ---------- 启动 ---------- */

function updateClock() {
  const now = new Date();
  $('#clock').textContent = `${pad2(now.getHours())}:${pad2(now.getMinutes())}:${pad2(now.getSeconds())}`;
}

function init() {
  updateClock();
  setInterval(updateClock, 1000);

  $('#signal-form').addEventListener('submit', onSignalSubmit);
  $('#signal-search').addEventListener('input', (event) => {
    app.filter = event.target.value;
    app.signalSig = '';
    if (app.state) renderSignals(app.state);
  });
  $('#signals').addEventListener('click', onSignalListClick);
  $('#event-clear').addEventListener('click', () => {
    app.eventCount = 0;
    $('#event-count').textContent = '0 条';
    $('#events').innerHTML = '<div class="empty">已清空显示，新事件会继续出现。</div>';
  });

  loadChatHistory();
  $('#chat-form').addEventListener('submit', (event) => {
    event.preventDefault();
    if (!app.chatBusy) sendChat();
  });
  $('#chat-send').addEventListener('click', () => {
    if (app.chatBusy) cancelChat();
    else sendChat();
  });
  $('#chat-input').addEventListener('keydown', onChatKeyDown);
  $('#chat-input').addEventListener('input', autoResizeChatInput);
  $('#chat-clear').addEventListener('click', clearChat);

  fetch('/api/info')
    .then((response) => response.json())
    .then((info) => {
      app.hubUrl = info?.hub ?? '';
      $('#hub-url').textContent = app.hubUrl;
      $('#hub-url').title = `中枢服务：${app.hubUrl}`;
    })
    .catch(() => undefined);

  pollLoop();
}

init();
