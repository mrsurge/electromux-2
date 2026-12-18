const fs=require('node:fs');
const {contextBridge,ipcRenderer}=require('electron');
const state={pid:process.pid,uid:Number(fs.readFileSync('/proc/self/status','utf8').match(/^Uid:\s+(\d+)/m)[1]),instance:Date.now()+':'+Math.random()};
contextBridge.exposeInMainWorld('recoveryProbe',{state:()=>state,ping:v=>ipcRenderer.invoke('unsandboxed-recovery:ping',v)});
