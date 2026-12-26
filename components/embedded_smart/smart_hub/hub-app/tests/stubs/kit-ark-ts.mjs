// @kit.ArkTS 的 util 的替身。OpenHarmony 的 TextEncoder.encodeInto(text) 直接返回 Uint8Array，
// TextDecoder.decodeToString(data) 返回字符串，与 Web 标准同名接口的参数不同，所以不能直接用全局的那两个类。
class TextEncoder {
  encodeInto(text = '') {
    return new globalThis.TextEncoder().encode(text);
  }
}

class TextDecoder {
  constructor() {
    this.decoder = new globalThis.TextDecoder('utf-8');
  }

  decodeToString(data) {
    return this.decoder.decode(data);
  }
}

export const util = { TextEncoder, TextDecoder };
