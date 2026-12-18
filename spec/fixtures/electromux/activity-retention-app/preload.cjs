const {contextBridge, ipcRenderer} = require('electron');
const instance = Date.now() + ':' + Math.random();
contextBridge.exposeInMainWorld('activityProbe', {
  instance: () => instance,
  echo: value => ipcRenderer.invoke('electromux-activity:echo', value),
  pending: id => ipcRenderer.invoke('electromux-activity:hold', id)
});
