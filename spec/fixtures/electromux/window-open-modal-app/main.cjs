const { app, BrowserWindow, WebContentsView } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const checks = [], requests = [], children = [];
const delay = ms => new Promise(resolve=>setTimeout(resolve,ms));
async function until(fn, label) {
  for (let i=0;i<120;++i) {
    if (await fn()) return;
    await delay(50);
  }
  throw Error('Timed out: '+label);
}
async function test() {
  const server = http.createServer((req,res)=>{
    if(req.url==='/portal.mjs' && fs.existsSync(path.join(__dirname,'portal.mjs'))) {
      res.writeHead(200,{'Content-Type':'text/javascript'});
      res.end(fs.readFileSync(path.join(__dirname,'portal.mjs')));
      return;
    }
    res.writeHead(200,{'Content-Type':'text/html'});
    res.end('<title>Editor</title><button id="dialog">Settings</button>');
  });
  await new Promise((ok,fail)=>server.once('error',fail).listen(0,'127.0.0.1',ok));
  try {
    const url='http://127.0.0.1:'+server.address().port+'/editor';
    const owner=new BrowserWindow({frame:false});
    await owner.loadURL('data:text/html,<title>Shell</title>');
    const pane=new WebContentsView({webPreferences:{partition:'persist:popup-fixture',sandbox:true}});
    owner.contentView.addChildView(pane);
    pane.setBounds({x:0,y:0,width:300,height:300});
    const editor=pane.webContents;
    await editor.loadURL(url);
    const evaluate = s=>editor.executeJavaScript(s,true);
    const nonce=await evaluate('window.docNonce=Math.random()');
    editor.setWindowOpenHandler(({url,frameName})=>{
      requests.push({url,frameName});
      return frameName==='te2-modal-surface' && url==='about:blank'
          ? {action:'allow',outlivesOpener:false,overrideBrowserWindowOptions:{
              parent:owner, modal:true,frame:false,width:260,height:180,show:true}}
          : {action:'deny'};
    });
    editor.on('did-create-window',(win,details)=>children.push({win,name:details.frameName}));
    assert(await evaluate('window.open("about:blank","denied")===null'));
    assert.equal(requests.length,1);
    assert.equal(children.length,0);
    assert.equal(await evaluate('docNonce'),nonce);
    checks.push('denial preserves opener');
    for(const label of ['Settings','Recent projects']){
      const opened=await evaluate(`(()=>{
        const child=window.open("", "te2-modal-surface","popup,width=260,height=180");
        if(!child || child===window) return false;
        window.popup=child;
        const button=document.getElementById('dialog');
        button.textContent=${JSON.stringify(label)};
        child.document.body.appendChild(button);
        return child.opener===window;
      })()`);
      assert.equal(opened,true);
      await until(()=>children.length===1,'did-create-window');
      const {win,name}=children[0];
      assert.equal(name,'te2-modal-surface');
      assert.equal(win.getParentWindow(),owner);
      assert.equal(win.webContents.session,editor.session);
      assert.notEqual(win.webContents.id,editor.id);
      assert.equal(await win.webContents.executeJavaScript('document.querySelector("#dialog").textContent'),label);
      assert.equal(await evaluate('document.querySelector("#dialog")===null'),true);
      await evaluate('document.body.appendChild(popup.document.getElementById("dialog"));popup.close();true');
      await until(()=>win.isDestroyed(),'popup close');
      children.pop();
      assert.equal(await evaluate('docNonce'),nonce);
      assert.equal(editor.getURL(),url);
      checks.push(label+' open, live DOM transfer, close');
    }
    if(fs.existsSync(path.join(__dirname,'portal.mjs'))) {
      assert.equal(await evaluate(`(async()=>{
        const {createSurfacePortalPresenter}=await import("/portal.mjs");
        window.te2DesktopSurfaceWindows={enabled:true};
        window.presenter=createSurfacePortalPresenter(window);
        window.entry={id:"settings",element:document.getElementById("dialog"),options:{label:"Settings"}};
        return presenter.open(entry);
      })()`),true);
      await until(()=>children.length===1,'real TE2 portal window');
      const child=children[0].win;
      assert.equal(await child.webContents.executeJavaScript(
          'document.querySelector(".te-modal-surface-window-root > #dialog")!==null'),true);
      await evaluate('presenter.close(entry);true');
      await until(()=>child.isDestroyed(),'real TE2 portal retired');
      assert.equal(await evaluate('entry.element===document.getElementById("dialog") && docNonce'),nonce);
      children.pop();
      checks.push('upstream TE2 portal module open and restore');
    }
    assert(await evaluate('Boolean(window.open("", "te2-modal-surface","popup,width=260,height=180"))'));
    await until(()=>children.length===1,'child before opener destruction');
    const remaining=children[0].win;
    pane.webContents.close();
    await until(()=>remaining.isDestroyed(),'non-outliving guest retired with opener');
    assert(!owner.isDestroyed());
    checks.push('retiring opener pane retires its guest and preserves shell');
  } finally {server.close();}
}
function finish(result) {
  fs.writeFileSync(path.join(__dirname,'result.json'),JSON.stringify({...result,checks,requests}));
  app.exit(result.success?0:1);
}
app.whenReady().then(test).then(()=>finish({success:true}),e=>finish({success:false,error:e.stack}));
