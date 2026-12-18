// Driver backgrounds Activity before writing this run's request marker.
const {app,dialog}=require('electron');const fs=require('node:fs');const path=require('node:path');const assert=require('node:assert/strict');
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
 const output=path.join(app.getPath('userData'),'electromux-error-box-background-test');fs.mkdirSync(output,{recursive:true});
 const run=Date.now();const report={success:false,run};
 fs.writeFileSync(path.join(output,'progress.json'),JSON.stringify({run,phase:'await-background'}));
 try {
  const deadline=Date.now()+45000;let requested=false;
  while(Date.now()<deadline){
   try{requested=JSON.parse(fs.readFileSync(path.join(output,'request.json'),'utf8')).run===run;}catch{}
   if(requested)break;await new Promise(resolve=>setTimeout(resolve,100));
  }
  assert(requested,'No fresh background request');assert(app.isReady());
  const start=Date.now();assert.equal(dialog.showErrorBox('Electromux background error Ω','No resumed Activity — 日本語 😀'),undefined);
  report.elapsedMs=Date.now()-start;assert(report.elapsedMs<1000,'fallback waited for native UI');
  report.success=true;
 }catch(error){report.error=String(error.stack);}
 fs.writeFileSync(path.join(output,'result.json'),JSON.stringify(report,null,2));
});
