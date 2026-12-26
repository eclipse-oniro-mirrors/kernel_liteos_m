// AgentGateway 的替身：只记录调用，不监听端口
import { world } from './world.mjs';

export class AgentGateway {
  constructor() {
    this.isReady = () => false;
    this.stateText = () => 'idle';
    this.listening = false;
    world().gateway = this;
  }

  setWorkspace() {}

  isListening() {
    return this.listening;
  }

  async start() {
    this.listening = true;
    world().events.push('gateway:listen');
  }

  stop() {
    this.listening = false;
  }

  resetSession() {
    world().events.push('gateway:resetSession');
  }
}
