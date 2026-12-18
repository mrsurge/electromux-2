const {contextBridge, ipcRenderer} = require('electron');
contextBridge.exposeInMainWorld('selectFixture', {
  focus: () => ipcRenderer.invoke('select-fixture:focus'),
  result: value => ipcRenderer.invoke('select-fixture:result', value)
});
