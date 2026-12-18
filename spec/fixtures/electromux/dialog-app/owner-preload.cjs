const { contextBridge, ipcRenderer } = require('electron');
contextBridge.exposeInMainWorld('dialogDemo', {
  open: () => ipcRenderer.invoke('electromux-demo:open-dialog')
});
