// Ordinary Electron APIs: stress load completion followed immediately by navigation.
const {app,BrowserWindow}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const directory=process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'),'electromux-navigation-order-test');
fs.mkdirSync(directory,{recursive:true});
const report={pid:process.pid,phase:'startup',success:false,iterations:0,trace:[]};
const write=()=>fs.writeFileSync(path.join(directory,'result.json'),JSON.stringify(report));
const trace=(event,...args)=>{
  report.trace.push({iteration:report.iterations,event,args});
  if(report.trace.length>100) report.trace.shift();
};
app.on('window-all-closed',()=>{});
write();
app.whenReady().then(async()=>{
  try {
    for(let i=0;i<100;i++) {
      report.iterations=i;
      const windows=[new BrowserWindow({show:false}),new BrowserWindow({show:false})];
      const url='data:text/html,<title>Navigation order</title><p>test</p>';
      for(let n=0;n<windows.length;n++) {
        const wc=windows[n].webContents;
        for(const name of ['did-start-loading','did-frame-finish-load','did-finish-load',
          'did-stop-loading','did-fail-load']) wc.on(name,(_event,...args)=>trace(n+':'+name,...args));
      }
      try {
        trace('load');
        await Promise.all(windows.map(w=>w.loadURL(url)));
        trace('resolved');
        await assert.rejects(windows[0].loadURL('invalid URL'),e=>e.code==='ERR_INVALID_URL');
        trace('invalid-rejected');
        await windows[0].loadURL(url+'#same-document');
        trace('hash-resolved');
        assert.equal(windows[0].webContents.getURL(),url+'#same-document');
      } finally {
        await Promise.all(windows.map(window=>new Promise(resolve=>{
          if(window.isDestroyed()) return resolve();
          window.once('closed',resolve);window.destroy();
        })));
      }
      report.iterations=i+1;write();
    }
    const bounded=async promise=>{
      let timer;
      try {return await Promise.race([promise,new Promise((_resolve,reject)=>{
        timer=setTimeout(()=>reject(new Error('Navigation promise did not settle')),5000);
      })]);} finally {clearTimeout(timer);}
    };
    const unsupported=new BrowserWindow({show:false});
    try {
      await bounded(assert.rejects(unsupported.loadURL('electromux-unknown-scheme://test'),
        error=>typeof error.errno==='number'));
      report.unsupportedSchemeRejected=true;
    } finally {
      await new Promise(resolve=>{unsupported.once('closed',resolve);unsupported.destroy();});
    }
    const destroyed=new BrowserWindow({show:false});
    const pending=destroyed.loadURL('data:text/html,<title>Immediately destroyed</title>');
    const closed=new Promise(resolve=>destroyed.once('closed',resolve));
    destroyed.destroy();
    await bounded(assert.rejects(pending,error=>[-2,-3].includes(error.errno)));
    await closed;report.immediateDestructionRejected=true;
    report.success=true;report.phase='complete';
  } catch(error) {report.phase='failed';report.error=String(error.stack);}
  write();
  if(process.env.ELECTROMUX_NAVIGATION_EXIT==='1') app.exit(report.success?0:1);
}).catch(error=>{report.phase='failed';report.error=String(error.stack);write();});
