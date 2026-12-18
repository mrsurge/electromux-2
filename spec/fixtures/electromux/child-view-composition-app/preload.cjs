const { contextBridge, ipcRenderer } = require('electron');
contextBridge.exposeInMainWorld('paneProbe', {
  identity: () => ipcRenderer.invoke('child-view:identity')
});
