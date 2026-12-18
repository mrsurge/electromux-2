// Narrow capability for the bundled second application window.
const {contextBridge, ipcRenderer} = require('electron');
contextBridge.exposeInMainWorld('windowShellDemo', {
  close: () => ipcRenderer.send('electromux-demo:second-window-close')
});
