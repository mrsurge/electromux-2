const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('aboutTest',{show:kind=>ipcRenderer.invoke('about-test:show',kind)});
