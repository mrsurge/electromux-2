const fs=require('node:fs');const path=require('node:path');
const {ipcRenderer,contextBridge}=require('electron');
const helper=require('./helper.cjs');
const uid=Number(fs.readFileSync('/proc/self/status','utf8').match(/^Uid:\s+(\d+)/m)[1]);
const state={pid:process.pid,uid,contextIsolated:process.contextIsolated,module:helper.value,node:process.versions.node,instance:Date.now()+'-'+Math.random()};
const api={state:()=>state,ping:value=>ipcRenderer.invoke('unsandboxed:ping',value)};
if(process.contextIsolated)contextBridge.exposeInMainWorld('nodePreloadProbe',api);else globalThis.nodePreloadProbe=api;
ipcRenderer.send('unsandboxed:loaded',state);
