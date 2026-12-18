const {contextBridge,ipcRenderer} = require('electron');
contextBridge.exposeInMainWorld('electromuxPicker', {
  browse: (path, hidden) => ipcRenderer.invoke('electromux-demo:browse', path, hidden),
  finish: selection => ipcRenderer.invoke('electromux-demo:picker-finish', selection)
});
