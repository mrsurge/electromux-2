const {app,BrowserWindow}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const report={success:false,platform:process.platform,checks:[]};
const expected={threw:true,name:'Error',message:'prompt() is not supported.'};
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
  let window;
  try {
    for(const preload of [false,true]) {
      window=new BrowserWindow({width:400,height:400,webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false,...(preload?{preload:path.join(__dirname,'preload.cjs')}:{})}});
      await window.loadFile(path.join(__dirname,'index.html'));
      for(const phase of ['load','reload']) {
        if(phase==='reload') await new Promise(resolve=>{window.webContents.once('did-finish-load',resolve);window.reload();});
        const state=await window.webContents.executeJavaScript('({main:mainPromptResult,isolated:window.isolatedPromptResult,node:typeof require})');
        assert.deepEqual(state.main,expected);
        assert.equal(state.node,'undefined');
        if(preload)assert.deepEqual(state.isolated,expected);
        else assert.equal(state.isolated,undefined);
        report.checks.push({preload,phase,state});
      }
      window.destroy();window=null;
    }
    report.success=true;
  }catch(error){report.error=String(error.stack);}
  finally {
    if(window&&!window.isDestroyed())window.destroy();
    const dir=path.join(app.getPath('userData'),'electromux-prompt-compat-test');
    fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));
    console.log('ELECTROMUX_PROMPT_RESULT '+JSON.stringify(report));app.exit(report.success?0:1);
  }
});
