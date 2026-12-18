const {contextBridge, ipcRenderer} = require('electron');
contextBridge.exposeInMainWorld('presentationDemo', {
  list: () => ipcRenderer.invoke('presentation:list'),
  open: name => ipcRenderer.invoke('presentation:open', name)
});
