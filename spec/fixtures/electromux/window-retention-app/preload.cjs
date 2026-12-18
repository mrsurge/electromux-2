const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('retentionProbe',{ping:value=>ipcRenderer.invoke('retention-probe:ping',value)});
