const { contextBridge, ipcRenderer } = require('electron');
contextBridge.exposeInMainWorld('dialogDemo', {
  choose: choice => {
    if (choice !== 'ok' && choice !== 'cancel') throw new TypeError('Invalid dialog choice');
    ipcRenderer.send('electromux-demo:choose', choice);
  }
});
