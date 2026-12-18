const {contextBridge, ipcRenderer} = require('electron');
globalThis.preloadOrder.push('window');
globalThis.preloadSecret = 'isolated';
let filesystemDenied = false;
try { require('node:fs'); } catch { filesystemDenied = true; }
contextBridge.exposeInMainWorld('preloadProbe', {
  state: () => ({order: globalThis.preloadOrder.slice(), contextId: process.contextId,
    sandboxed: process.sandboxed, isolated: process.contextIsolated,
    type: process.type, platform: process.platform, node: process.versions.node,
    electron: process.versions.electron, filesystemDenied,
    env: process.env.ELECTROMUX_PRELOAD_ACCEPTANCE}),
  invoke: value => ipcRenderer.invoke('electromux-preload:invoke', value),
  reject: () => ipcRenderer.invoke('electromux-preload:reject'),
  send: value => ipcRenderer.send('electromux-preload:send', value),
  requestReply: () => new Promise(resolve => {
    ipcRenderer.once('electromux-preload:reply', (_event, value) => resolve(value));
    ipcRenderer.send('electromux-preload:request-reply');
  })
});
ipcRenderer.send('electromux-preload:ready');

ipcRenderer.on('electromux-preload:from-browser', (_event, id, value) => {
  ipcRenderer.send('electromux-preload:delivered', id, value);
});
