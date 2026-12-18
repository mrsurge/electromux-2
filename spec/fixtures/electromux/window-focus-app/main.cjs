const {app,BrowserWindow,Menu,ipcMain}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');const path=require('node:path');
const report={success:false,platform:process.platform,checks:[],events:[]};
const windows=[];const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
app.on('window-all-closed',()=>{});
ipcMain.handle('focus-probe:ping',(event,value)=>({sender:event.sender.id,value}));
app.whenReady().then(async()=>{
  const wait=async(fn,label)=>{for(let i=0;i<60;i++){if(await fn())return;await delay(100);}throw new Error('Timed out: '+label);};
  const create=async options=>{
    const w=new BrowserWindow({width:440,height:400,webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false,preload:path.join(__dirname,'preload.cjs')},...options});windows.push(w);
    for(const event of ['focus','blur','show','hide','closed']) w.on(event,()=>report.events.push({id:w.id,event}));
    await w.loadFile(path.join(__dirname,'index.html'));return w;
  };
  const ev=(w,code)=>w.webContents.executeJavaScript(code);
  const focused=w=>w.isFocused()&&BrowserWindow.getFocusedWindow()===w;
  try {
    const first=await create({});const second=await create({});
    await delay(400); // Allow independent host/demo startup to settle before explicit focus.
    const ids=windows.map(w=>({window:w.id,contents:w.webContents.id,nonce:null,frame:w.webContents.mainFrame}));
    for(let i=0;i<windows.length;i++)ids[i].nonce=await ev(windows[i],'focusNonce');
    const surfaceBaseline=process.platform==='android'?windows.map(w=>JSON.parse(process._linkedBinding('electromux_window_surface_probe').windowDraggingState(w))):null;
    report.surfaceBaseline=surfaceBaseline;
    if(surfaceBaseline)for(const state of surfaceBaseline){assert.equal(state.workspace,true);assert.equal(state.surfaceCreates,1);assert.equal(state.surfaceDestroys,0);}
    const menu=Menu.buildFromTemplate([{role:'selectall',id:'select'}]);
    for(const w of [first,second,first,second]){
      const before=report.events.length;w.focus();await wait(()=>focused(w),'focus '+w.id);
      await wait(()=>report.events.slice(before).some(e=>e.id===w.id&&e.event==='focus'),'focus event');
      await wait(()=>ev(w,'document.hasFocus()'),'renderer document focused');
      for(const peer of windows.filter(peer=>peer!==w))
        await wait(async()=>!await ev(peer,'document.hasFocus()'),'inactive renderer document blurred');
      assert.equal(w.webContents.isDevToolsFocused(),false);
      await ev(w,"document.querySelector('#editor').focus();document.querySelector('#editor').setSelectionRange(0,0);true");
      menu._activate(menu.getMenuItemById('select').commandId);
      await wait(()=>ev(w,"(()=>{const e=document.querySelector('#editor');return e.selectionEnd===e.value.length&&e.selectionStart===0})()"),'global editing target');
      assert.deepEqual(await ev(w,"focusProbe.ping('café 日本語')"),{sender:w.webContents.id,value:'café 日本語'});
      if(process.platform==='android') {
        const state=JSON.parse(process._linkedBinding('electromux_window_surface_probe').windowDraggingState(w));
        assert.equal(state.windowAnimations,0);
      }
      report.checks.push('focus-query-event-editing-ipc:'+w.id);
    }
    first.focus();await wait(()=>focused(first),'first before repeated focus');
    await ev(first,"document.querySelector('#editor').focus();document.querySelector('#editor').setSelectionRange(2,8);true");
    const beforeRepeated=report.events.length;
    const binding=process.platform==='android'?process._linkedBinding('electromux_window_surface_probe'):null;
    const nativeBefore=binding?JSON.parse(binding.windowDraggingState(first)):null;
    for(let i=0;i<5;i++){first.focus();await delay(60);}
    assert(focused(first));
    assert.deepEqual(await ev(first,"(()=>{const e=document.querySelector('#editor');return [document.activeElement===e,e.selectionStart,e.selectionEnd]})()"),[true,2,8]);
    assert(!report.events.slice(beforeRepeated).some(e=>['focus','blur','hide','show'].includes(e.event)));
    if(binding){
      const after=JSON.parse(binding.windowDraggingState(first));
      assert.equal(after.showOrder,nativeBefore.showOrder);assert.equal(after.activeWindow,true);
    }
    report.checks.push('repeated-active-focus-keeps-selection-element-events-and-native-order');
    second.focus();await wait(()=>focused(second),'second for preserved editor');
    await wait(async()=>!await ev(first,'document.hasFocus()'),'first renderer blurred');
    assert.deepEqual(await ev(first,"(()=>{const e=document.querySelector('#editor');return [document.activeElement===e,e.selectionStart,e.selectionEnd]})()"),[true,2,8]);
    first.focus();await wait(()=>focused(first),'first editor resume');
    await wait(()=>ev(first,'document.hasFocus()'),'first renderer refocused');
    assert.deepEqual(await ev(first,"(()=>{const e=document.querySelector('#editor');return [document.activeElement===e,e.selectionStart,e.selectionEnd]})()"),[true,2,8]);
    report.checks.push('inactive-renderer-blurs-with-editor-selection-retained-and-restored');
    for(let i=0;i<2;i++){
      assert.equal(windows[i].webContents.id,ids[i].contents);
      assert.strictEqual(windows[i].webContents.mainFrame,ids[i].frame);
      assert.equal(await ev(windows[i],'focusNonce'),ids[i].nonce);
    }
    assert(!report.events.some(e=>['hide','show','closed'].includes(e.event)));
    if(surfaceBaseline)for(let i=0;i<2;i++){
      const state=JSON.parse(binding.windowDraggingState(windows[i]));
      (report.surfaceAfterFocus??=[]).push(state);
      assert.equal(state.surfaceCreates,surfaceBaseline[i].surfaceCreates);
      assert.equal(state.surfaceDestroys,0);
    }
    report.checks.push('reorder-retains-window-contents-frame-dom-and-rendering-surface-no-lifecycle-events');
    second.hide();first.focus();await wait(()=>focused(first),'first after hide');
    second.focus();await delay(200);assert(focused(first));assert.equal(second.isVisible(),false);
    report.checks.push('hidden-focus-noop');
    const modal=await create({parent:first,modal:true});await wait(()=>focused(modal),'modal');
    first.focus();await delay(250);
    report.modalOwnerFocus={modalFocused:focused(modal),ownerFocused:focused(first)};
    if(process.platform==='android'){assert(focused(modal));report.checks.push('android-modal-owner-focus-does-not-bypass-child');}
    modal.destroy();await wait(()=>modal.isDestroyed(),'modal destroyed');first.focus();await wait(()=>focused(first),'owner restored');
    report.checks.push('owner-focus-after-modal-close');
    report.success=true;
  }catch(error){report.error=String(error.stack);report.windows=windows.filter(w=>!w.isDestroyed()).map(w=>({id:w.id,focused:w.isFocused(),visible:w.isVisible()}));}
  finally{
    ipcMain.removeHandler('focus-probe:ping');for(const w of windows.reverse())if(!w.isDestroyed())w.destroy();
    const dir=path.join(app.getPath('userData'),'electromux-window-focus-test');fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));
    console.log('ELECTROMUX_FOCUS_RESULT '+JSON.stringify(report));app.exit(report.success?0:1);
  }
});
