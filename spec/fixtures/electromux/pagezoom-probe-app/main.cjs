const {app,BrowserWindow,ipcMain}=require('electron');
const fs=require('node:fs'),path=require('node:path'),http=require('node:http');
const assert=require('node:assert/strict');
const probe=process._linkedBinding('electromux_window_surface_probe');
const delay=ms=>new Promise(r=>setTimeout(r,ms));
let owner,peer,other,server;
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
 const result={success:false,checks:[],measurements:[]};
 const html=`<meta name="viewport" content="width=device-width,initial-scale=1"><title>Android page scaling probe</title><style>body{font:20px sans-serif;overflow-wrap:anywhere}pre{white-space:pre-wrap}input{max-width:80%}button,input{min-height:48px;margin:8px}#target{width:160px}</style><h2>Android scaling probe</h2><button onclick="scale(0)">100%</button><button onclick="scale(2)">144%</button><button onclick="scale(-2)">69%</button><p id="scale">100%</p><button id="target" onclick="this.textContent='Hits '+(++hits)">Tap target</button><input placeholder="Type here"><p>Try pinch zoom, then tap the target and type. Scaling buttons use the Android Chromium path.</p><pre id="metrics"></pre><script>let hits=0;async function scale(v){await scalingProbe.set(v);document.querySelector('#scale').textContent=v===0?'100%':v===2?'144%':'69%'}setInterval(()=>metrics.textContent=JSON.stringify({width:innerWidth,dpr:devicePixelRatio,pinch:visualViewport.scale,hits}),250)</script>`;
 const measure=w=>w.webContents.executeJavaScript('({width:innerWidth,clientWidth:document.documentElement.clientWidth,dpr:devicePixelRatio,pinch:visualViewport.scale,nonce:globalThis.probeNonce ||= Math.random()})');
 const set=async(w,l)=>{assert(probe.probePageZoom(w,l));await delay(500);};
 const create=()=>{const w=new BrowserWindow({width:500,height:700,webPreferences:{preload:path.join(__dirname,'preload.cjs')}});w.setMenu(null);return w;};
 try{
  server=http.createServer((req,res)=>{res.setHeader('Content-Type','text/html; charset=utf-8');res.end(html);});await new Promise(r=>server.listen(0,'127.0.0.1',r));
  const port=server.address().port,url='http://127.0.0.1:'+port;
  owner=create();peer=create();other=create();
  await owner.loadURL(url+'/one');await peer.loadURL(url+'/two');await other.loadURL('http://localhost:'+port+'/other');
  for(const w of [owner,peer,other])await set(w,0);
  const baseline=await measure(owner);await set(owner,2);
  const scaled=await measure(owner),sameHost=await measure(peer),differentHost=await measure(other);
  result.measurements.push({baseline,scaled,sameHost,differentHost});
  assert(scaled.dpr>baseline.dpr);assert.equal(scaled.pinch,1);assert.equal(differentHost.dpr,baseline.dpr);result.checks.push('page-scale-independent-of-pinch-and-different-host');
  result.sameHostSharingObserved=sameHost.dpr!==baseline.dpr;
  await owner.loadURL(url+'/navigation');await delay(500);result.afterNavigation=await measure(owner);result.checks.push('navigation-measurement-recorded');
  await set(owner,0);await set(peer,0);await set(other,0);
  peer.destroy();other.destroy();owner.focus();
  ipcMain.handle('scaling-probe:set',(e,level)=>{if(e.sender!==owner.webContents||e.senderFrame!==owner.webContents.mainFrame)throw Error('Untrusted');assert([0,2,-2].includes(level));return probe.probePageZoom(owner,level);});
  result.success=true;
 }catch(e){result.error=e.stack;}
 const dir=path.join(app.getPath('userData'),'electromux-pagezoom-probe');fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(path.join(dir,'qualification.json'),JSON.stringify(result,null,2));
});
