const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('pickerTest',{open:kind=>ipcRenderer.invoke('picker-test:open',kind)});
