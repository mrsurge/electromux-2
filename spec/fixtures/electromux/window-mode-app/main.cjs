const {app,BrowserWindow}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const report={success:false,checks:[],events:[]};
const windows=[];
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
  const wait=async fn=>{for(let i=0;i<60;i++){if(await fn())return;await delay(100);}throw Error('Transition timed out');};
  const create=async hints=>{
    const w=new BrowserWindow({show:false,width:300,height:400,presentationHints:hints});windows.push(w);
    await w.loadURL('data:text/html,<meta name="viewport" content="width=device-width,initial-scale=1"><title>Mode test</title><input value="retained"><script>window.modeNonce=Math.random()</script>');
    w.show();return w;
  };
  const state=w=>w.webContents.executeJavaScript('({nonce:modeNonce,text:document.querySelector("input").value,width:innerWidth,height:innerHeight})');
  try{
    const w=await create({role:'document',presentation:'floating',animation:'none'});
    await delay(400);const before=await state(w);const contents=w.webContents,frame=contents.mainFrame;
    for(const event of ['maximize','unmaximize','resize'])w.on(event,()=>report.events.push(event));
    assert.equal(w.isMaximized(),false);
    assert.equal(w.isFullScreen(),false);
    w.maximize();await wait(()=>w.isMaximized());await wait(async()=> (await state(w)).width>before.width);
    assert.equal(w.isFullScreen(),false);
    assert.strictEqual(w.webContents,contents);assert.strictEqual(contents.mainFrame,frame);
    w.unmaximize();await wait(()=>!w.isMaximized());await wait(async()=>JSON.stringify(await state(w))===JSON.stringify(before));
    await wait(()=>report.events.includes('maximize')&&report.events.includes('unmaximize'));
    report.checks.push('fill-float-roundtrip-retains-geometry-window-frame-document');
    w.resizable=false;assert.equal(w.isResizable(),false);w.setResizable(true);assert.equal(w.resizable,true);
    w.maximizable=false;assert.equal(w.isMaximizable(),false);
    w.maximize();await wait(()=>w.isMaximized()); // capability controls user affordance, not programmatic maximize
    w.unmaximize();w.setMaximizable(true);assert.equal(w.maximizable,true);
    report.checks.push('standard-capability-methods-properties-programmatic-maximize');
    const locked=await create({role:'document',presentation:'fill',android:{allowFloating:false}});
    assert.equal(locked.isMaximized(),true);locked.unmaximize();assert.equal(locked.isMaximized(),true);
    report.checks.push('fill-only-hint-refuses-floating');
    const count=BrowserWindow.getAllWindows().length;
    for(const options of [
      {resizable:'yes'}, {maximizable:1},
      {presentationHints:{role:'document',android:{allowFloating:'no'}}},
      {presentationHints:{role:'document',presentation:'floating',android:{allowFloating:false}}}
    ]) assert.throws(()=>new BrowserWindow(options));
    assert.equal(BrowserWindow.getAllWindows().length,count);
    report.checks.push('invalid-capabilities-rejected-without-window-leak');
    report.success=true;
  }catch(error){report.error=String(error.stack);}
  finally{
    for(const w of windows.reverse())if(!w.isDestroyed())w.destroy();
    const dir=path.join(app.getPath('userData'),'electromux-window-mode-test');fs.mkdirSync(dir,{recursive:true});
    fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));console.log('ELECTROMUX_WINDOW_MODE_RESULT '+JSON.stringify(report));
  }
});
