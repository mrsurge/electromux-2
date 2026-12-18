const {contextBridge,ipcRenderer}=require('electron');
let fsAvailable=false;
try{require('node:fs');fsAvailable=true;}catch{}
contextBridge.exposeInMainWorld('sandboxedProbe',{
 state:()=>({sandboxed:process.sandboxed,fsAvailable}),
 ping:value=>ipcRenderer.invoke('unsandboxed:ping',value)
});
