const { contextBridge, ipcRenderer } = require('electron');
const session = new URL(location.href).searchParams.get('target');
contextBridge.exposeInMainWorld('inspector', {
  call: (method, params) => ipcRenderer.invoke('electromux-inspector-' + session, method, params),
  listen(callback) {
    ipcRenderer.on('electromux-inspector-event', (_event, method, data) => callback(method, data));
  }
});
