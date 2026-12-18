const {ipcRenderer}=require('electron');
globalThis.preloadMarker='from-preload';
globalThis.sharedProbe={ping:value=>ipcRenderer.invoke('isolation:ping',value)};
ipcRenderer.send('isolation:loaded',{isolated:process.contextIsolated,sandboxed:process.sandboxed});
