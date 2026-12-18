const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('focusProbe',{ping:value=>ipcRenderer.invoke('focus-probe:ping',value)});
