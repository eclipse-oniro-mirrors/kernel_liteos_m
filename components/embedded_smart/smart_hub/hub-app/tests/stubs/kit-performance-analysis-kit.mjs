import { log } from './world.mjs';
export const hilog = {
  info: (domain, tag, message) => log('info', tag, message),
  warn: (domain, tag, message) => log('warn', tag, message),
  error: (domain, tag, message) => log('error', tag, message)
};
