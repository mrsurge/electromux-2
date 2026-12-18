const {app,BrowserWindow,Menu}=require('electron');
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),http=require('node:http');
let window,server;app.on('window-all-closed',()=>{});
const pause=ms=>new Promise(r=>setTimeout(r,ms));
app.whenReady().then(async()=>{
 const r={success:false,platform:process.platform,checks:[]};
 const near=(a,b)=>assert(Math.abs(a-b)<1e-6,`${a} != ${b}`);
 try{
  server=http.createServer((q,s)=>s.end('<meta name="viewport" content="width=device-width,initial-scale=1"><title>Zoom API test</title><p>Zoom API test</p>'));await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  window=new BrowserWindow({width:500,height:700});window.setMenu(null);const wc=window.webContents;const url='http://127.0.0.1:'+server.address().port;await window.loadURL(url);await pause(1000);
  wc.setZoomLevel(0);near(wc.getZoomLevel(),0);wc.setZoomLevel(2);near(wc.getZoomLevel(),2);near(wc.getZoomFactor(),1.44);r.checks.push('methods-level-factor-roundtrip');
  wc.zoomFactor=1.2;near(wc.zoomLevel,1);wc.zoomLevel=-2;near(wc.zoomFactor,Math.pow(1.2,-2));r.checks.push('properties-roundtrip');
  for(const v of [0,-1])assert.throws(()=>wc.setZoomFactor(v),/greater than 0.0/);r.checks.push('nonpositive-factor-original-error');
  const menu=Menu.buildFromTemplate(['zoomin','zoomout','resetzoom'].map(role=>({id:role,role})));
  wc.setZoomLevel(0);for(const [role,expected] of [['zoomin',.5],['zoomout',0],['zoomin',.5],['resetzoom',0]]){menu.getMenuItemById(role).click({},window,wc);near(wc.getZoomLevel(),expected);}r.checks.push('three-original-menu-roles');
  wc.setZoomLevel(2);await window.loadURL(url+'/next');await pause(300);near(wc.getZoomLevel(),2);r.checks.push('same-host-navigation-retains-level');wc.setZoomLevel(0);
  r.success=true;
 }catch(e){r.error=e.stack;}
 finally{const dir=path.join(app.getPath('userData'),'electromux-zoom-api-test');fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(r,null,2));if(window&&!window.isDestroyed())window.destroy();server?.close();}
});
