const {contextBridge, ipcRenderer} = require('electron');
contextBridge.exposeInMainWorld('presentationDialog', {
  choose: choice => ipcRenderer.send('presentation:choose', choice)
});
