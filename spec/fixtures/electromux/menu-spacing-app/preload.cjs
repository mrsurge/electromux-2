const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('spacingTest',Object.fromEntries(['inspect','ping','focus','popup','close','refresh','floating','destroy-floating'].map(name=>[name,()=>ipcRenderer.invoke('spacing:'+name)])));
