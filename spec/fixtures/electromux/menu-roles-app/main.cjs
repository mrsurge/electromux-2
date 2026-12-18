const {app,BrowserWindow,Menu}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');const path=require('node:path');
const report={success:false,platform:process.platform,checks:[],defaults:[]};
const pause=ms=>new Promise(r=>setTimeout(r,ms));
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
 let owner,peer;
 const dir=path.join(app.getPath('userData'),'electromux-menu-roles-test');fs.mkdirSync(dir,{recursive:true});
 try{
  const roles=['about','close','copy','cut','delete','forcereload','front','help','hide','hideothers','minimize','paste','pasteandmatchstyle','quit','redo','reload','resetzoom','selectall','services','recentdocuments','clearrecentdocuments','showsubstitutions','togglesmartquotes','togglesmartdashes','toggletextreplacement','startspeaking','stopspeaking','toggledevtools','togglefullscreen','undo','unhide','window','zoom','zoomin','zoomout','togglespellchecker','appmenu','filemenu','editmenu','viewmenu','windowmenu','sharemenu'];
  const menu=Menu.buildFromTemplate(roles.map(role=>({id:role,role})));
  report.defaults=menu.items.map(i=>({role:i.role,label:i.label,enabled:i.enabled,type:i.type,accelerator:i.accelerator??null,submenu:i.submenu?.items.map(j=>j.role||j.type)??null}));
  assert.equal(report.defaults.length,roles.length);report.checks.push('all-42-role-defaults-recorded');
  owner=new BrowserWindow({show:true});peer=new BrowserWindow({show:false});owner.setMenu(null);peer.setMenu(null);
  const url='data:text/html,<title>Menu role qualification</title><body>Role qualification</body>';
  await owner.loadURL(url);await peer.loadURL(url);await pause(1500);
  const nonce=()=>owner.webContents.executeJavaScript('globalThis.roleNonce ||= Math.random()');
  const peerNonce=await peer.webContents.executeJavaScript('globalThis.roleNonce=Math.random()');
  const activate=role=>menu.getMenuItemById(role).click({},owner,owner.webContents);
  for(const role of ['reload','forcereload']){
   const old=await nonce();const loaded=new Promise(r=>owner.webContents.once('did-finish-load',r));activate(role);await Promise.race([loaded,pause(8000).then(()=>{throw Error(role+' timeout');})]);
   assert.notEqual(await nonce(),old);assert.equal(await peer.webContents.executeJavaScript('roleNonce'),peerNonce);report.checks.push(role+'-only-explicit-owner');
  }
  let vetoes=0;const veto=e=>{e.preventDefault();vetoes++;};owner.on('close',veto);activate('close');await pause(200);assert.equal(vetoes,1);assert.equal(owner.isDestroyed(),false);owner.removeListener('close',veto);
  const closed=new Promise(r=>owner.once('closed',r));activate('close');await closed;assert.equal(peer.isDestroyed(),false);report.checks.push('close-cancellable-and-owner-isolated');
  let quitEvents=0;const cancel=e=>{e.preventDefault();quitEvents++;};app.on('before-quit',cancel);
  menu.getMenuItemById('quit').click({},null,null);await pause(200);assert.equal(quitEvents,1);assert.equal(peer.isDestroyed(),false);app.removeListener('before-quit',cancel);report.checks.push('quit-parentless-original-before-quit-cancellation');
  report.success=true;
 }catch(e){report.error=e.stack;}
 finally{fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));for(const w of [owner,peer])if(w&&!w.isDestroyed())w.destroy();}
});
