const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('shellTest',{open:()=>ipcRenderer.invoke('shell-test:open'),close:()=>ipcRenderer.invoke('shell-test:close')});
