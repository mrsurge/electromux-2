const {app,BrowserWindow,Menu}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');const path=require('node:path');
const output=path.join(app.getPath('userData'),'electromux-menu-accelerators-test');
const report={success:false,platform:process.platform,checks:[]};
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
 let win,sequence=0,prevent=false;const calls=[],inputs=[];
 try {
  fs.mkdirSync(output,{recursive:true});
  const menu=Menu.buildFromTemplate([{label:'Keys',submenu:[
   {id:'action',label:'Action',accelerator:'CommandOrControl+Shift+H',click:(item,owner,event)=>calls.push({id:item.id,owner:owner?.id,control:event.ctrlKey,shift:event.shiftKey})},
   {id:'disabled',label:'Disabled',enabled:false,accelerator:'Control+Shift+D',click:item=>calls.push({id:item.id})},
   {id:'unregistered',label:'Display only',registerAccelerator:false,accelerator:'Control+Shift+U',click:item=>calls.push({id:item.id})},
   {id:'hidden',label:'Hidden',visible:false,accelerator:'Control+Shift+J',click:item=>calls.push({id:item.id})},
   {label:'Nested',submenu:[{id:'check',label:'Check',type:'checkbox',accelerator:'Control+Shift+K',click:item=>calls.push({id:item.id,checked:item.checked})}]},
   {id:'duplicate-first',label:'Duplicate first',accelerator:'Control+Shift+L',click:item=>calls.push({id:item.id})},
   {id:'duplicate-last',label:'Duplicate last',accelerator:'Control+Shift+L',click:item=>calls.push({id:item.id})}
  ]}]);
  win=new BrowserWindow({width:600,height:480});win.setMenu(menu);
  win.webContents.on('before-input-event',(event,input)=>{inputs.push(input);if(prevent)event.preventDefault();});
  await win.loadURL('data:text/html,<title>Electromux accelerator qualification</title><h2>Keyboard accelerator qualification</h2><input id="text"><script>document.addEventListener("keydown",e=>{if(window.blockKeys)e.preventDefault()})</script>');
  win.show();win.focus();await delay(250);
  assert.equal(menu.getMenuItemById('action').accelerator,'CommandOrControl+Shift+H');
  assert.equal(menu.getMenuItemById('unregistered').registerAccelerator,false);
  assert(menu.items[0].submenu._getAcceleratorTextAt(0).includes('H'));
  report.checks.push('original-model-parsing-and-shortcut-label');
  async function key(name,letter,expected){
   win.focus();
   const focusDeadline=Date.now()+3000;
   while(!win.isFocused()&&Date.now()<focusDeadline)await delay(25);
   assert(win.isFocused(),'Fixture must own keyboard focus: '+name);
   await delay(100);
   const before=calls.length;const id=++sequence;
   report.lastRequest={name,focused:win.isFocused(),windows:BrowserWindow.getAllWindows().map(w=>({id:w.id,focused:w.isFocused(),url:w.webContents.getURL()}))};
   fs.writeFileSync(path.join(output,'request.json'),JSON.stringify({id,name,key:letter,modifiers:10}));
   const deadline=Date.now()+30000;
   while(Date.now()<deadline){try{if(JSON.parse(fs.readFileSync(path.join(output,'ack.json'))).id===id)break;}catch{}await delay(50);}
   assert(Date.now()<deadline,'No keyboard driver response: '+name);await delay(180);
   assert.deepEqual(calls.slice(before).map(x=>x.id),expected,name);report.checks.push(name);
  }
  await key('source-owner-shortcut-callback','H',['action']);assert.equal(calls.at(-1).owner,win.id);assert(calls.at(-1).control&&calls.at(-1).shift);
  assert(inputs.some(i=>i.type==='keyDown'&&i.control&&i.shift));
  await key('disabled-no-activation','D',[]);
  await key('registerAccelerator-false-no-activation','U',[]);
  await key('hidden-item-still-registered','J',['hidden']);
  await key('nested-checkbox-activation','K',['check']);assert.equal(calls.at(-1).checked,true);
  await key('duplicate-last-wins','L',['duplicate-last']);
  prevent=true;await key('before-input-preventDefault','H',[]);prevent=false;
  win.webContents.setIgnoreMenuShortcuts(true);await key('ignore-menu-shortcuts','H',[]);
  win.webContents.setIgnoreMenuShortcuts(false);await key('restore-menu-shortcuts','H',['action']);
  win.setMenuBarVisibility(false);await key('hidden-bar-still-registered','H',['action']);win.setMenuBarVisibility(true);
  menu.getMenuItemById('action').enabled=false;await key('live-disable','H',[]);menu.getMenuItemById('action').enabled=true;
  win.setMenu(null);await key('menu-removal','H',[]);win.setMenu(menu);
  await win.webContents.executeJavaScript('window.blockKeys=true');await key('renderer-preventDefault','H',[]);
  report.success=true;report.inputs=inputs;report.calls=calls;
 } catch(error){report.error=String(error.stack);report.inputs=inputs;report.calls=calls;}
 finally{if(win&&!win.isDestroyed())win.destroy();Menu.setApplicationMenu(null);fs.mkdirSync(output,{recursive:true});fs.writeFileSync(path.join(output,'result.json'),JSON.stringify(report,null,2));app.exit(report.success?0:1);}
});
