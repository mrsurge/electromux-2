const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('closeTest',{allow:()=>ipcRenderer.send('beforeunload-back:allow'),onStatus:fn=>ipcRenderer.on('beforeunload-back:status',(_event,value)=>fn(value))});
