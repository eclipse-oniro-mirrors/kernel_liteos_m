/*
 * 应用本机接口中查询 OneConnect 设备的部分。
 *
 * 中枢服务（hub-core）不直接使用设备管理，它通过下面两个只读查询了解应用接入了哪些设备，
 * 并取走这些设备上报的情况。AgentGateway 把路径以 /oneconnect/ 开头的请求交给这里的 handleOneConnectRequest。
 *
 *   GET /oneconnect/devices              已接入的设备，以及各自在不在线
 *       应答 { ok, running, devices: [{ udid, name, type, online }] }
 *   GET /oneconnect/events?since=<序号>   序号大于 since 的设备上报（有人经过、唤醒上报），序号从小到大
 *       应答 { ok, epoch, seq, events: [{ seq, type, udid, eventId, wakeId, score, loudness, timestamp }] }
 *
 * 数据来自设备管理服务：
 * - 设备管理没有启动时，running 为 false，设备列表是空的；
 * - 设备上报只保留最近的一些条数，序号按收到的先后递增。应用重启后序号从 1 重新开始，epoch 是编号的批次，
 *   它随应用重启而改变。seq 是目前已经收到的最大序号，调用方下一次用它作为 since。
 *
 * 这个文件不使用 OpenHarmony 的接口，可以在电脑上测试（tests/oneconnect-routes.test.mjs）。
 */

import type { DeviceService } from './DeviceService';
import { DeviceReport } from './DeviceService';

const DEVICES_PATH: string = '/oneconnect/devices';
const EVENTS_PATH: string = '/oneconnect/events';

/** 一个查询的应答：HTTP 状态码和响应体 */
export class OneConnectReply {
  status: number = 200;
  body: string = '';
}

/** 应答里的一台设备 */
class DeviceItem {
  udid: string = '';
  name: string = '';
  type: string = '';
  online: boolean = false;
}

/** GET /oneconnect/devices 的应答 */
class DevicesBody {
  ok: boolean = true;
  running: boolean = false;
  devices: DeviceItem[] = [];
}

/** GET /oneconnect/events 的应答 */
class EventsBody {
  ok: boolean = true;
  /** 设备上报编号的批次，应用重启后会变 */
  epoch: number = 0;
  seq: number = 0;
  events: DeviceReport[] = [];
}

/** 查询串中 since 的值；没有给出或者不是不小于 0 的整数时返回 -1 */
function sinceOf(query: string): number {
  for (const pair of query.split('&')) {
    const separator: number = pair.indexOf('=');
    if (pair.slice(0, separator) !== 'since') {
      continue;
    }
    const value: string = pair.slice(separator + 1);
    return /^[0-9]+$/.test(value) ? Number(value) : -1;
  }
  return -1;
}

/** 出错时的响应体，与 AgentGateway 的相同 */
class ErrorBody {
  ok: boolean = false;
  error: string = '';
}

function reject(status: number, error: string): OneConnectReply {
  const body: ErrorBody = new ErrorBody();
  body.error = error;
  const reply: OneConnectReply = new OneConnectReply();
  reply.status = status;
  reply.body = JSON.stringify(body);
  return reply;
}

/**
 * 处理路径以 /oneconnect/ 开头的请求，数据取自 service。
 * 两个查询都只读。写法与 AgentGateway 一致：请求有误时回答 400，其余的请求回答 404，
 * 响应体都是 { ok: false, error }。
 */
export function handleOneConnectRequest(service: DeviceService, method: string, path: string, query: string): OneConnectReply {
  if (method !== 'GET' || (path !== DEVICES_PATH && path !== EVENTS_PATH)) {
    return reject(404, '接口不存在');
  }
  const reply: OneConnectReply = new OneConnectReply();
  if (path === DEVICES_PATH) {
    const body: DevicesBody = new DevicesBody();
    body.running = service.isRunning();
    if (body.running) {
      for (const device of service.getSnapshot().paired) {
        const item: DeviceItem = new DeviceItem();
        item.udid = device.udid;
        item.name = device.displayName;
        item.type = device.typeLabel;
        item.online = device.state === 'online';
        body.devices.push(item);
      }
    }
    reply.body = JSON.stringify(body);
    return reply;
  }
  const since: number = sinceOf(query);
  if (since < 0) {
    return reject(400, 'since 必须是不小于 0 的整数');
  }
  const body: EventsBody = new EventsBody();
  body.epoch = service.reportEpoch();
  body.events = service.recentReports(since);
  body.seq = service.lastReportSeq();
  reply.body = JSON.stringify(body);
  return reply;
}
