const {app,BrowserWindow,Menu}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const report={success:false,platform:process.platform,versions:process.versions,checks:[]};
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
app.whenReady().then(async()=>{
  let window;
  try {
    window=new BrowserWindow({width:600,height:700,webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false}});
    const menu=Menu.buildFromTemplate(['undo','redo','cut','copy','paste','selectall'].map(role=>({id:role,role})));
    window.setMenu(menu);
    await window.loadFile(path.join(__dirname,'index.html'));
    window.show();
    const evaluate=code=>window.webContents.executeJavaScript(code);
    const wait=async(fn,label)=>{for(let i=0;i<50;i++){if(await fn())return;await delay(100);}report.dom=await evaluate(`({active:document.activeElement.id,focused:document.hasFocus(),source:document.querySelector('#source').value,start:document.querySelector('#source').selectionStart,end:document.querySelector('#source').selectionEnd})`);report.windows=BrowserWindow.getAllWindows().map(w=>({id:w.id,focused:w.isFocused(),contentsId:w.webContents.id}));throw new Error('Timed out: '+label);};
    await wait(()=>window.isFocused(),'native focus');
    const activate=role=>menu.getMenuItemById(role).click({},window,window.webContents);
    const focus=async(id,start,end)=>{
      await evaluate(`document.querySelector('#${id}').focus();document.querySelector('#${id}').setSelectionRange(${start},${end});true`);
      await delay(100);
    };
    const value=id=>evaluate(`document.querySelector('#${id}').value`);
    const text='Alpha café 日本語 😀';
    await evaluate(`document.querySelector('#source').value=${JSON.stringify(text)};true`);
    await focus('source',0,0);
    menu._activate(menu.getMenuItemById('selectall').commandId);
    await delay(200);
    report.globalFocusProbe={target:window.id,windows:BrowserWindow.getAllWindows().map(w=>({id:w.id,focused:w.isFocused(),contentsId:w.webContents.id})),selection:await evaluate("(()=>{const e=document.querySelector('#source');return {active:document.activeElement.id,focused:document.hasFocus(),start:e.selectionStart,end:e.selectionEnd,length:e.value.length}})()")};
    await focus('source',0,0);activate('selectall');
    await wait(async()=>evaluate(`(()=>{const e=document.querySelector('#source');return e.selectionStart===0&&e.selectionEnd===e.value.length})()`),'select all');
    report.checks.push('selectall-selects-focused-textarea');
    activate('copy');await delay(200);await focus('target',0,0);activate('paste');
    await wait(async()=>(await value('target'))===text,'copy/paste Unicode');
    assert.equal(await value('source'),text);report.checks.push('copy-paste-exact-Unicode-and-source-preserved');
    await focus('source',0,5);activate('cut');
    await wait(async()=>(await value('source'))===text.slice(5),'cut');
    report.checks.push('cut-removes-only-selected-text');
    activate('undo');await wait(async()=>(await value('source'))===text,'undo');
    activate('redo');await wait(async()=>(await value('source'))===text.slice(5),'redo');
    report.checks.push('undo-redo-native-edit-history');
    await focus('target',0,text.length);activate('paste');
    await wait(async()=>(await value('target'))==='Alpha','cut clipboard paste');
    assert.equal(await value('source'),text.slice(5));report.checks.push('cut-paste-replaces-target-selection-only');
    await evaluate("document.querySelector('#source').readOnly=true;true");
    await focus('source',0,text.length);activate('cut');await delay(200);
    assert.equal(await value('source'),text.slice(5));report.checks.push('readonly-cut-does-not-modify-source');
    report.prompt=await evaluate("(()=>{try{return {returned:prompt('Electron compatibility probe')}}catch(e){return {threw:true,name:e.name,message:e.message}}})()");
    report.final={source:await value('source'),target:await value('target')};
    report.success=true;
  } catch(error) {report.error=String(error.stack);}
  finally {
    const dir=path.join(app.getPath('userData'),'electromux-editing-menu-test');
    fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));
    console.log('ELECTROMUX_EDITING_RESULT '+JSON.stringify(report));
    if(window&&!window.isDestroyed())window.destroy();
    app.exit(report.success?0:1);
  }
});
