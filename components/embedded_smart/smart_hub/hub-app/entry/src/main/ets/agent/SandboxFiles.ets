/**
 * 应用沙箱内的文件操作（ArkTS 文件接口的简单封装）。
 *
 * 所有路径都位于应用自己的沙箱目录内，应用卸载时一并清除。
 */
import { fileIo } from '@kit.CoreFileKit';

/** 让出主线程一次：系统会结束主线程连续阻塞超过 6 秒的应用，批量文件操作需要分批进行 */
function yieldToEventLoop(): Promise<void> {
  return new Promise<void>((resolve: (value: void) => void): void => {
    setTimeout((): void => {
      resolve();
    }, 0);
  });
}

/** 读取文本文件；文件不存在或无法读取时返回空串 */
export function readTextIfPresent(path: string): string {
  try {
    return fileIo.readTextSync(path);
  } catch (e) {
    return '';
  }
}

/** 写入文本文件，覆盖已有内容 */
export function writeText(path: string, text: string): void {
  const file = fileIo.openSync(path,
    fileIo.OpenMode.CREATE | fileIo.OpenMode.READ_WRITE | fileIo.OpenMode.TRUNC);
  try {
    fileIo.writeSync(file.fd, text);
  } finally {
    fileIo.closeSync(file);
  }
}

/** 写入二进制文件，覆盖已有内容 */
export function writeBytes(path: string, data: Uint8Array): void {
  const bytes = data.buffer.slice(data.byteOffset, data.byteOffset + data.byteLength) as ArrayBuffer;
  const file = fileIo.openSync(path,
    fileIo.OpenMode.CREATE | fileIo.OpenMode.READ_WRITE | fileIo.OpenMode.TRUNC);
  try {
    fileIo.writeSync(file.fd, bytes);
  } finally {
    fileIo.closeSync(file);
  }
}

/** 确保目录存在（含多级父目录） */
export function ensureDir(path: string): void {
  if (!fileIo.accessSync(path)) {
    fileIo.mkdirSync(path, true);
  }
}

/**
 * 删除目录及其中的全部内容；目录不存在时什么也不做。
 * 文件较多时分批进行，每批之间让出主线程。
 */
export async function removeTree(path: string): Promise<void> {
  if (!fileIo.accessSync(path)) {
    return;
  }
  try {
    fileIo.rmdirSync(path);
    return;
  } catch (e) {
    // 系统接口要求目录为空时才能删除：下面逐项清理
  }
  const names: string[] = fileIo.listFileSync(path);
  for (let i = 0; i < names.length; i++) {
    const child = `${path}/${names[i]}`;
    if (fileIo.statSync(child).isDirectory()) {
      await removeTree(child);
    } else {
      fileIo.unlinkSync(child);
    }
    if (i % 200 === 199) {
      await yieldToEventLoop();
    }
  }
  fileIo.rmdirSync(path);
}
