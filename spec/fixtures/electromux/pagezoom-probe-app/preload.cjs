const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('scalingProbe',{set:level=>ipcRenderer.invoke('scaling-probe:set',level)});
