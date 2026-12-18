const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('presentationDialog', {
  choose: (choice, text) => ipcRenderer.send('electromux-demo:choose',choice,text)
});
