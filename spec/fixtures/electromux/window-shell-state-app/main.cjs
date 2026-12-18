// Standard Electron state/identity checks, with an Android presentation hint only.
const {app,BrowserWindow}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
const report={success:false,checks:[],events:[]};
const windows=[];
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
  const wait=async test=>{for(let i=0;i<60;i++){if(test())return;await delay(100);}throw Error('State transition timed out');};
  try {
    const first=new BrowserWindow({show:false});windows.push(first);
    const floating=new BrowserWindow({show:false,width:340,height:420,
      ...(process.platform==='android'?{presentationHints:{role:'document',presentation:'floating',animation:'none'}}:{})});
    windows.push(floating);
    for(const w of windows){
      await w.loadURL('data:text/html,<title>Shell state test</title><input value="retained"><script>window.nonce=Math.random()</script>');
      w.show();
    }
    await delay(400);
    const state=await floating.webContents.executeJavaScript('({nonce, text:document.querySelector("input").value})');
    const contents=floating.webContents, frame=contents.mainFrame;
    for(const name of ['minimize','restore','show','hide'])floating.on(name,()=>report.events.push(name));
    floating.minimize();await wait(()=>floating.isMinimized());
    assert.equal(floating.isVisible(),false);
    await wait(()=>report.events.includes('minimize'));
    floating.minimize();await delay(100);
    assert.equal(report.events.filter(x=>x==='minimize').length,1);
    floating.restore();await wait(()=>!floating.isMinimized()&&floating.isVisible());
    await wait(()=>report.events.includes('restore'));
    assert.strictEqual(floating.webContents,contents);assert.strictEqual(contents.mainFrame,frame);
    assert.deepEqual(await contents.executeJavaScript('({nonce, text:document.querySelector("input").value})'),state);
    report.checks.push('minimize-restore-events-and-window-frame-document-retention');
    floating.minimize();await wait(()=>floating.isMinimized());floating.show();
    await wait(()=>!floating.isMinimized()&&floating.isVisible());
    report.checks.push('show-restores-minimized-window');
    floating.hide();assert.equal(floating.isVisible(),false);assert.equal(floating.isMinimized(),false);
    floating.show();assert.equal(floating.isVisible(),true);
    report.checks.push('explicit-hide-distinct-from-minimize');
    const veto=event=>event.preventDefault();floating.on('close',veto);floating.close();await delay(150);
    assert.equal(floating.isDestroyed(),false);assert.equal(floating.isVisible(),true);
    floating.removeListener('close',veto);floating.close();await wait(()=>floating.isDestroyed());
    assert.equal(first.isDestroyed(),false);
    report.checks.push('cancellable-close-preserves-independent-peer');
    report.success=true;
  } catch(error){report.error=String(error.stack);}
  finally {
    for(const w of windows.reverse())if(!w.isDestroyed())w.destroy();
    const dir=path.join(app.getPath('userData'),'electromux-window-shell-state-test');
    fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));
    console.log('ELECTROMUX_SHELL_STATE_RESULT '+JSON.stringify(report));
  }
});
