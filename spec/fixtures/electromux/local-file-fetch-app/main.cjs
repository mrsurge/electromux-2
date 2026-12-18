const {app,BrowserWindow}=require('electron');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {pathToFileURL}=require('node:url');
app.on('window-all-closed',()=>{});
const report={success:false,checks:[]},windows=[];
app.whenReady().then(async()=>{
 try{
  for(const sandbox of [true,false]){
   const w=new BrowserWindow({show:false,webPreferences:{sandbox,nodeIntegration:false,contextIsolation:true}});windows.push(w);
   for(let round=0;round<2;round++){
    await w.loadFile(path.join(__dirname,'index.html'));
    const result=await w.webContents.executeJavaScript('Promise.race([fileProbe,new Promise((_,reject)=>setTimeout(()=>reject(Error("file fetch timeout")),5000))])');
    assert.deepEqual(result,{value:'local-café-日本語'});
   }
   await w.loadURL('data:text/html,<title>Opaque-origin negative probe</title>');
   const url=pathToFileURL(path.join(__dirname,'data.json')).href;
   assert.equal(await w.webContents.executeJavaScript(`fetch(${JSON.stringify(url)}).then(()=>true,()=>false)`),false);
   report.checks.push({sandbox,externalScript:true,localFetch:true,unicode:true,navigations:2,opaqueOriginFileDenied:true});
  }
  report.success=true;
 }catch(error){report.error=error.stack;}
 finally{
  for(const w of windows)if(!w.isDestroyed())w.destroy();
  const dir=process.env.ELECTROMUX_EVIDENCE_DIR||path.join(app.getPath('userData'),'electromux-local-file-fetch-test');fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));app.exit(report.success?0:1);
 }
});
