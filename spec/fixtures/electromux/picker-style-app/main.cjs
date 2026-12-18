// Real public Electron picker calls. Owner destruction cancels; no fake native results.
const {app,BrowserWindow,dialog}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const output=path.join(app.getPath('userData'),'electromux-picker-style-test');
fs.mkdirSync(output,{recursive:true});
const entries=path.join(output,'entries');fs.mkdirSync(path.join(entries,'Folder A'),{recursive:true});
for(const name of ['alpha.txt','café 日本語.txt','.hidden.txt'])fs.writeFileSync(path.join(entries,name),'picker fixture\n');
const report={success:false,platform:process.platform,checks:[],teardown:[]};
const pause=ms=>new Promise(resolve=>setTimeout(resolve,ms));
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
 let owner;
 try{
  for(const [name,save,properties,hints] of [
   ['open',false,['openFile'],{id:'import-files',classes:['compact']}],
   ['directory',false,['openDirectory'],{style:{'border-radius':'0'}}],
   ['multiple',false,['openFile','multiSelections','showHiddenFiles'],{}],
   ['save',true,['showOverwriteConfirmation'],{parts:{filename:{id:'save-name'},accept:{style:{'border-width':'2px','border-style':'solid','border-color':'#80aaff'}}}}]
  ]){
   owner=new BrowserWindow({width:420,height:400});owner.removeMenu();
   await owner.loadURL('data:text/html,<title>Native picker styling qualification</title><p>Real Electron picker: '+name+'</p>');
   await pause(650);
   fs.writeFileSync(path.join(output,'progress.json'),JSON.stringify({name,at:Date.now()}));
   const promise=dialog[save?'showSaveDialog':'showOpenDialog'](owner,{
    title:'Native picker CSS: '+name,defaultPath:save?path.join(entries,'new-file.txt'):entries,
    filters:[{name:'Text files',extensions:['txt']},{name:'All files',extensions:['*']}],
    properties,presentationHints:hints
   });
   let requestedAt=0;let closedAt=0;
   owner.once('closed',()=>{closedAt=Date.now();});
   const timer=setTimeout(()=>{requestedAt=Date.now();owner.destroy();},5000);
   const result=await promise;clearTimeout(timer);
   assert.deepEqual(result,save?{canceled:true,filePath:undefined}:{canceled:true,filePaths:[]});
   const resultAt=Date.now();
   for(let i=0;i<200&&!owner.isDestroyed();i++)await pause(50);
   report.teardown.push({name,requestedAt,resultAt,closedAt,observedAt:Date.now(),destroyed:owner.isDestroyed()});
   assert(owner.isDestroyed(),'Picker owner did not retire within 10 seconds');
   report.checks.push(name+':styled-owner-destruction-original-cancel-result');
  }
  report.success=true;
 }catch(error){report.error=String(error.stack);}
 finally{if(owner&&!owner.isDestroyed())owner.destroy();}
 fs.writeFileSync(path.join(output,'result.json'),JSON.stringify(report,null,2));
 app.exit(report.success?0:1);
});
