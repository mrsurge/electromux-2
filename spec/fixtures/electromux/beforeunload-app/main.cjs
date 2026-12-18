const {app,BrowserWindow}=require('electron');const assert=require('node:assert/strict');const fs=require('node:fs');const path=require('node:path');
const report={success:false,platform:process.platform,checks:[]};let w;
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
const wait=async(fn)=>{for(let i=0;i<100;i++){if(fn())return;await delay(40);}throw new Error('Timed out waiting for close/veto');};
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
 try {
  for(const value of ['undefined','false',"''"]) {
   w=new BrowserWindow({width:400,height:300});w.removeMenu();
   let veto=0,closed=0;const fired=[];
   w.on('closed',()=>closed++);w.webContents.on('will-prevent-unload',()=>veto++);w.webContents.on('-before-unload-fired',(_e,proceed)=>fired.push(proceed));
   await w.loadURL('data:text/html,'+encodeURIComponent(`<h2>Beforeunload ${value}</h2><script>window.beforeCount=0;window.onbeforeunload=()=>{beforeCount++;return ${value};};</script>`));
   await delay(400);
   w.close();
   if(value==='undefined') {await wait(()=>closed===1);assert.equal(veto,0);report.checks.push('undefined-allows-close');}
   else {
    await wait(()=>veto>0||closed>0);assert.equal(closed,0,'renderer veto must keep window alive');assert.equal(veto,1);
    await wait(()=>fired.length>0);assert.equal(fired.at(-1),false);assert.equal(await w.webContents.executeJavaScript('beforeCount'),1);
    w.close();await wait(()=>veto===2);await wait(()=>fired.length===2);assert.equal(closed,0);
    w.webContents.once('will-prevent-unload',event=>event.preventDefault());w.close();await wait(()=>closed===1);assert.equal(veto,3);
    report.checks.push(value+'-veto-repeated-and-main-override');
   }
  }
  w=new BrowserWindow({width:400,height:300});w.removeMenu();let veto=0;
  w.webContents.on('will-prevent-unload',()=>veto++);
  await w.loadURL('data:text/html,<script>window.beforeCount=0;window.onbeforeunload=()=>{beforeCount++;return false;};</script>');await delay(400);
  const prevent=event=>event.preventDefault();w.on('close',prevent);w.close();await delay(300);
  assert(!w.isDestroyed());assert.equal(await w.webContents.executeJavaScript('beforeCount'),0);assert.equal(veto,0);
  report.checks.push('main-close-veto-before-renderer');
  w.removeListener('close',prevent);let closeEvent=0;w.on('close',()=>closeEvent++);w.destroy();await wait(()=>w.isDestroyed());assert.equal(veto,0);assert.equal(closeEvent,0);
  report.checks.push('destroy-bypasses-close-and-renderer-veto');
  w=new BrowserWindow({width:400,height:300});w.removeMenu();
  await w.loadURL('data:text/html,<script>window.onbeforeunload=()=>false;</script>');await delay(400);
  const original=w.webContents.getURL();
  await w.webContents.executeJavaScript("console.log('beforeunload navigation gesture')",true);
  await assert.rejects(Promise.race([
   w.loadURL('data:text/html,navigation-target'),
   delay(4000).then(()=>{throw new Error('Navigation veto promise timed out');})
  ]),error=>error.code==='ERR_ABORTED');
  assert.equal(w.webContents.getURL(),original);
  // Let Chromium finish cancellation before starting another navigation.
  await delay(200);
  w.webContents.once('will-prevent-unload',event=>event.preventDefault());
  await w.loadURL('data:text/html,navigation-allowed');
  assert.equal(w.webContents.getURL(),'data:text/html,navigation-allowed');
  w.destroy();await wait(()=>w.isDestroyed());
  report.checks.push('navigation-veto-rejects-and-main-override-allows');report.success=true;
 }catch(error){report.error=String(error.stack);}
 finally{
  if(w&&!w.isDestroyed())w.destroy();
  const output=path.join(app.getPath('userData'),'electromux-beforeunload-test');fs.mkdirSync(output,{recursive:true});fs.writeFileSync(path.join(output,'result.json'),JSON.stringify(report,null,2));
  console.log('ELECTROMUX_BEFOREUNLOAD_RESULT '+JSON.stringify(report));app.exit(report.success?0:1);
 }
});
