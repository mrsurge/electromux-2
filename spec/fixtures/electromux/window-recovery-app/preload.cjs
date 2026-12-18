const {contextBridge, ipcRenderer} = require('electron');
const instance = Date.now() + ':' + Math.random();
contextBridge.exposeInMainWorld('windowRecovery', {
  state: () => ({contextId:process.contextId, pid:process.pid, instance}),
  echo: value => ipcRenderer.invoke('electromux-recovery:echo', value)
});
