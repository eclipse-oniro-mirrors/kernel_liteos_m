// tools/gateway-stub.mjs 的类型说明，供 tests/e2e 引用。
export interface GatewayProxyOptions {
  /** 监听端口，缺省为 8766 */
  port?: number;
  /** Agent 的工作目录 */
  workdir?: string;
  /** 上游 OpenDesk 的地址；没有给出时收到 /message 固定回复 */
  opendesk?: string;
  /** 把收到的请求追加记录到这个文件 */
  recordFile?: string;
  /** 输出一行日志的函数，缺省写到标准输出 */
  log?: (line: string) => void;
}

export interface GatewayProxy {
  url: string;
  close(): Promise<void>;
}

export function startGatewayProxy(options?: GatewayProxyOptions): Promise<GatewayProxy>;
