const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('syncProbe',{complete:token=>ipcRenderer.send('sync-probe:complete',token)});
