const {contextBridge}=require('electron');
let result;
try { result={returned:prompt('isolated preload','café 日本語')}; }
catch(error) { result={threw:true,name:error.name,message:error.message}; }
contextBridge.exposeInMainWorld('isolatedPromptResult',result);
