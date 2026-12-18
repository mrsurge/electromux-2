const {app,BrowserWindow,Menu,MenuItem,nativeImage}=require('electron');
const assert=require('node:assert/strict');const fs=require('node:fs');const path=require('node:path');
const output=path.join(app.getPath('userData'),'electromux-menu-icons-test');
const report={success:false,platform:process.platform,checks:[]};
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
 let window;
 try {
  fs.mkdirSync(output,{recursive:true});
  const pixels=Buffer.alloc(512*256*4);for(let i=0;i<pixels.length;i+=4){pixels[i]=230;pixels[i+1]=100;pixels[i+2]=40;pixels[i+3]=255;}
  const wide=nativeImage.createFromBitmap(pixels,{width:512,height:256});assert(!wide.isEmpty());
  const iconPath=path.join(output,'icon.png');fs.writeFileSync(iconPath,wide.toPNG());
  const item=new MenuItem({id:'image',label:'Image value',icon:wide});assert.strictEqual(item.icon,wide);
  const file=new MenuItem({id:'path',label:'Path value',icon:iconPath});assert.strictEqual(file.icon,iconPath);
  assert.equal(nativeImage.createFromPath(iconPath).getSize().width,512);
  report.checks.push('native-image-and-path-original-values');
  const calls=[];
  const menu=Menu.buildFromTemplate([{label:'Icons',icon:wide,submenu:[item,file,
   {id:'check',label:'Checked with icon',icon:wide,type:'checkbox',checked:true,click:entry=>calls.push(entry.checked)},
   {id:'radio',label:'Radio with icon',icon:wide,type:'radio',checked:true},
   {label:'No icon'},{label:'Disabled icon',icon:wide,enabled:false},
   {label:'Nested',icon:wide,submenu:[{label:'Leaf',icon:wide}]},
   {label:'Empty image',icon:nativeImage.createEmpty()}]}]);
  window=new BrowserWindow({width:400,height:300});window.setMenu(menu);
  await window.loadURL('data:text/html,<h2>Native menu icon model</h2>');await delay(200);
  const replacement=nativeImage.createFromBuffer(wide.toPNG());
  item.icon=replacement;assert.strictEqual(item.icon,replacement);await delay(100);
  assert.throws(()=>{item.icon={bad:true};},/icon must be/);assert.strictEqual(item.icon,replacement);
  item.icon=null;assert.equal(item.icon,null);await delay(100);
  item.icon=iconPath;assert.equal(item.icon,iconPath);await delay(100);
  report.checks.push('live-replace-clear-path-and-invalid-preserves-value');
  const sub=menu.items[0].submenu;sub._activate(menu.getMenuItemById('check').commandId);
  assert.deepEqual(calls,[false]);assert.strictEqual(menu.getMenuItemById('check').icon,wide);
  assert(menu.getMenuItemById('radio').checked);report.checks.push('icons-coexist-with-original-check-radio-state');
  Menu.setApplicationMenu(menu);await delay(100);window.setMenu(null);
  report.checks.push('native-snapshot-large-aspect-icon-and-menu-removal');report.success=true;
 } catch(error){report.error=String(error.stack);}
 finally{if(window&&!window.isDestroyed())window.destroy();Menu.setApplicationMenu(null);fs.mkdirSync(output,{recursive:true});fs.writeFileSync(path.join(output,'result.json'),JSON.stringify(report,null,2));app.exit(report.success?0:1);}
});
