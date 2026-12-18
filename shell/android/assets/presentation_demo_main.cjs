// Bundled host demo, independent of the installed application's source.
const {app, BrowserWindow, Menu, MenuItem, nativeImage, dialog, ipcMain} = require('electron');
const path = require('node:path');
const fs = require('node:fs/promises');
const os = require('node:os');
const {pathToFileURL} = require('node:url');
const binding = process._linkedBinding('electromux_window_surface_probe');
// Small app-supplied bitmap icons exercise ordinary Electron nativeImage values.
const demoIcons = Object.fromEntries(['info','folder'].map(kind => {
  const size=64, pixels=Buffer.alloc(size*size*4);
  const paint=(x,y,r,g,b)=>pixels.set([b,g,r,255],(y*size+x)*4);
  for(let y=0;y<size;y++)for(let x=0;x<size;x++) {
    if(kind==='info' && (x-31.5)**2+(y-31.5)**2<29**2) {
      paint(x,y,45,130,220);
      if(x>=28&&x<36&&((y>=14&&y<22)||(y>=28&&y<49)))paint(x,y,255,255,255);
    }
    if(kind==='folder' && x>=4&&x<60&&((y>=20&&y<53)||(x<29&&y>=12&&y<22)))
      paint(x,y,240,180,45);
  }
  return [kind,nativeImage.createFromBitmap(pixels,{width:size,height:size})];
}));
const mobile = {overscroll:'none', cornerRadius:12, mobile:{width:'available', edgePadding:10}};
function demoCorners(android) {
  const radius = Number(process.env.ELECTROMUX_DEMO_CORNER_RADIUS);
  return radius > 0 && radius <= 64 ? {...android, cornerRadius:radius} : android;
}
const examples = {
  blur:{placement:'center-owner', animation:'fade'},
  bottom:{placement:'bottom-center', animation:{enter:'pop-up-from-bottom',exit:'pop-down-to-bottom'}},
  raised:{placement:'bottom-center', offset:{y:-24}, animation:{enter:'pop-up-from-bottom',exit:'pop-down-to-bottom'}, animationTiming:'0.5x', android:{cornerRadius:24}},
  centered:{placement:'center-owner', animation:{enter:'fade',exit:'fade'}, animationTiming:'2x', android:{cornerRadius:24,draggable:true}},
  'fade-entry':{placement:'center-owner', animation:{enter:'fade',exit:'none'}, animationTiming:'150ms'},
  instant:{placement:'center-owner', animation:'none'},
  system:{placement:'center-owner', animation:{enter:'fade',exit:'fade'}, animationTiming:'system', android:{cornerRadius:24}}
};
let child;
let childMoves=0, childMoved=0;
let owner;
let secondWindow;
let floatingWindow;
let picker;
const focusEvents=[];
app.on('browser-window-focus', (_event, window) => {
  if (![owner,child,picker].includes(window)) return;
  focusEvents.push({event:'focus',id:window.id});
  if(focusEvents.length>32)focusEvents.shift();
});
app.on('browser-window-blur', (_event, window) => {
  if (![owner,child,picker].includes(window)) return;
  focusEvents.push({event:'blur',id:window.id});
  if(focusEvents.length>32)focusEvents.shift();
});
const backgroundDismiss = new Set(['raised', 'fade-entry', 'system']);
const modalExamples = new Set(['centered', 'instant', 'blur']);

// TE2's focus-handoff policy: a blur alone (e.g. Android app switching)
// must never close a dialog. Only another Electron window taking focus does.
function installFocusHandoff(window, close) {
  let armed = window.isFocused(), blurred = false, requested = false;
  const focus = () => { armed = true; blurred = false; };
  const blur = () => { if (armed && !requested) { armed = false; blurred = true; } };
  const handoff = (_event, focused) => {
    if (!blurred || requested || window.isDestroyed()) return;
    if (focused === window) return focus();
    requested = true;
    close();
  };
  const dispose = () => {
    window.off('focus', focus); window.off('blur', blur);
    app.off('browser-window-focus', handoff);
  };
  window.on('focus', focus); window.on('blur', blur);
  app.on('browser-window-focus', handoff);
  window.once('closed', dispose);
}
function trustedOwner(event) {
  return owner && !owner.isDestroyed() && event.sender === owner.webContents &&
    event.senderFrame === owner.webContents.mainFrame &&
    event.senderFrame.url === 'file:///android_asset/index.html';
}
function report(result) {
  binding.reportPresentationDemoResult(JSON.stringify(result));
  if (owner && !owner.isDestroyed()) owner.webContents.send('electromux-demo:result', result);
}
let sessionId;
let sessionAwake = false;
const sessionState = () => ({active: Boolean(sessionId), awake: sessionAwake});
let demoMenu;
let contextMenu;
let contextState = {shows:0,closes:0,callbacks:0,lastAction:null};
let demoTitleVisible=true;
function reportChrome(window) {
  if (window && !window.isDestroyed()) window.webContents.send('electromux-demo:chrome-state',
    {title:demoTitleVisible,menu:window.isMenuBarVisible()});
}
function makeDemoMenu(window) {
  const action=(name)=>(item, focusedWindow, event)=>report({menuAction:name,
    checked:item.checked,windowId:focusedWindow?.id ?? null,
    triggeredByAccelerator:event.triggeredByAccelerator});
  const menu=Menu.buildFromTemplate([
    {label:'&File',submenu:[
      {id:'hello',label:'Hello from native menu',accelerator:'CommandOrControl+Shift+H',icon:demoIcons.info,click:action('hello')},
      {label:'Cycle Hello icon',click:()=>{const item=menu.getMenuItemById('hello');item.icon=item.icon===demoIcons.info?demoIcons.folder:item.icon===demoIcons.folder?null:demoIcons.info;report({menuAction:'cycle-icon',icon:item.icon===demoIcons.info?'info':item.icon===demoIcons.folder?'folder':'none'});}},
      {label:'More',icon:demoIcons.folder,submenu:[{label:'Nested action',accelerator:'Alt+Shift+N',icon:demoIcons.info,click:action('nested')}]},
      {type:'separator'},
      {label:'Disabled action',icon:demoIcons.info,enabled:false,click:action('disabled')},
      {id:'extra',label:'Extra action',visible:false,click:action('extra')}
    ]},
    {label:'&Edit',submenu:[{role:'undo'},{role:'redo'},{type:'separator'},
      {role:'cut'},{role:'copy'},{role:'paste'},{role:'selectall'}]},
    {label:'&View',submenu:[
      {label:'Minimize this window',click:()=>window.minimize()},
      {id:'show-title',label:'Native title bar',type:'checkbox',checked:demoTitleVisible,
        click:item=>{demoTitleVisible=item.checked;
          binding.configureDemoTitleBar(window,process.env.ELECTROMUX_DEMO_NAME || 'Electromux',demoTitleVisible);reportChrome(window);}},
      {id:'show-extra',label:'Show extra File action',type:'checkbox',click:item=>{
        menu.getMenuItemById('extra').visible=item.checked;report({menuAction:'show-extra',checked:item.checked});}},
      {id:'rename',label:'Rename Hello action',click:()=>{
        const hello=menu.getMenuItemById('hello');hello.label=hello.label==='Hello from native menu'?'Hello (updated live)':'Hello from native menu';
        report({menuAction:'rename',label:hello.label});}},
      {type:'separator'},
      {id:'mode-a',label:'Mode A',type:'radio',checked:true,click:action('mode-a')},
      {id:'mode-b',label:'Mode B',type:'radio',click:action('mode-b')},
      {type:'separator'},
      {label:'Hide menu bar',click:()=>{window.setMenuBarVisibility(false);reportChrome(window);}}
    ]}
  ]);
  // Append through the original Menu/MenuItem API as well as buildFromTemplate.
  menu.append(new MenuItem({label:'Help',submenu:[{label:'About this demo',click:action('about-demo')}]}));
  return menu;
}
function openOwner() {
  // Java can retire the surface before AW posts native WebContents destruction.
  // Do not acknowledge a stale wrapper or a new window that has not shown yet.
  if (owner && !owner.isDestroyed()) return binding.isWindowPresented(owner);
  if (!app.isReady() || child) return false;
  const window = new BrowserWindow({show:false,width:16384,height:16384,
    title:'Electromux IPC demo',
    presentationHints:{role:'document',presentation:'fill',android:{allowFloating:false}},
    webPreferences:{
      preload:path.join(__dirname,'presentation_owner_preload.cjs'),
      sandbox:true,contextIsolation:true,nodeIntegration:false}});
  owner = window;
  demoTitleVisible=true;
  binding.configureDemoTitleBar(window,process.env.ELECTROMUX_DEMO_NAME || 'Electromux',demoTitleVisible);
  demoMenu=makeDemoMenu(window); window.setMenu(demoMenu);
  contextState={shows:0,closes:0,callbacks:0,lastAction:null};
  const contextAction=name=>(item,focused)=>{
    contextState.lastAction={action:name,checked:item.checked,windowId:focused?.id ?? null};
    report({contextMenu:true,...contextState.lastAction});
  };
  contextMenu=Menu.buildFromTemplate([
    {label:'Hello · café 日本語',icon:demoIcons.info,click:contextAction('hello')},
    {id:'context-check',label:'Checked option',icon:demoIcons.info,type:'checkbox',checked:true,click:contextAction('checkbox')},
    {label:'Choice A',type:'radio',checked:true,click:contextAction('radio-a')},
    {label:'Choice B',type:'radio',click:contextAction('radio-b')},
    {type:'separator'},
    {label:'More',icon:demoIcons.folder,submenu:[{label:'Nested action',icon:demoIcons.info,click:contextAction('nested')}]},
    {label:'Disabled action',icon:demoIcons.info,enabled:false,click:contextAction('disabled')}
  ]);
  window.webContents.on('context-menu', (_event, params) => {
    if (owner !== window || window.isDestroyed() || child || picker || !contextMenu) return;
    const counters=contextState;
    counters.nativeRequest={x:params.x,y:params.y,linkURL:params.linkURL,
      linkText:params.linkText,srcURL:params.srcURL,mediaType:params.mediaType,
      selectionText:params.selectionText,isEditable:params.isEditable,
      editFlags:params.editFlags,menuSourceType:params.menuSourceType};
    report({contextMenu:true,...counters});
    contextMenu.popup({window,...(params.selectionText ? {} : {x:params.x,y:params.y}),frame:params.frame,callback:()=>{
      counters.callbacks++;
      if(owner===window && !window.isDestroyed()) report({contextMenu:true,closed:true,...counters});
    }});
  });
  contextMenu.on('menu-will-show',()=>{contextState.shows++;});
  contextMenu.on('menu-will-close',()=>{contextState.closes++;});
  window.once('closed', () => {
    if (secondWindow && !secondWindow.isDestroyed()) secondWindow.destroy();
    if (floatingWindow && !floatingWindow.isDestroyed()) floatingWindow.destroy();
    if (child && !child.isDestroyed()) child.destroy();
    if (picker && !picker.isDestroyed()) picker.destroy();
    if (owner === window) { owner = null; demoMenu=null; contextMenu=null; }
  });
  window.webContents.once('did-finish-load', () => window.show());
  window.loadURL('file:///android_asset/index.html').catch(error => {
    report({error:error.message}); window.destroy();
  });
  // did-finish-load shows the window; the next Activity retry acknowledges it.
  return false;
}
let dismissChild = () => false;
exports.install = () => {
  ipcMain.handle('electromux-demo:second-window', (event, floating = false) => {
    if (!trustedOwner(event) || typeof floating !== 'boolean') throw new Error('Untrusted window request');
    const previous = floating ? floatingWindow : secondWindow;
    if (previous && !previous.isDestroyed()) {
      previous.show(); previous.focus();
      return {windowId:previous.id, reused:true};
    }
    const window = new BrowserWindow({show:false, width:340,height:420,
      title:floating ? 'Floating demo window' : 'Second demo window',
      ...(floating ? {presentationHints:{role:'document',presentation:'floating',
        placement:'center-screen'}} : {}),
      webPreferences:{preload:path.join(__dirname,'window_shell_preload.cjs'),
        sandbox:true,contextIsolation:true,nodeIntegration:false}});
    if (floating) floatingWindow = window; else secondWindow = window;
    const contextAction = action => (item, focused) => report({
      contextMenu:true, windowId:window.id, focusedWindowId:focused?.id ?? null,
      action, checked:item.checked, floating});
    const windowContextMenu = Menu.buildFromTemplate([
      {role:'cut'}, {role:'copy'}, {role:'paste'}, {role:'selectAll'},
      {type:'separator'},
      {label:'Hello · café 日本語',icon:demoIcons.info,click:contextAction('hello')},
      {label:'Checked option',type:'checkbox',checked:true,click:contextAction('checkbox')},
      {label:'More',icon:demoIcons.folder,submenu:[
        {label:'Nested action',icon:demoIcons.info,click:contextAction('nested')}]}
    ]);
    window.webContents.on('context-menu', (_event, params) => {
      if (window.isDestroyed()) return;
      report({contextMenu:true,windowId:window.id,floating,selectionText:params.selectionText,
        isEditable:params.isEditable,requested:true});
      windowContextMenu.popup({window,frame:params.frame,
        ...(params.selectionText ? {} : {x:params.x,y:params.y}),
        callback:()=>report({contextMenu:true,windowId:window.id,floating,closed:true})});
    });
    let vetoClose = false;
    window.on('close', event => {
      if (vetoClose) { event.preventDefault(); report({windowId:window.id,closeVetoed:true}); }
    });
    window.setMenu(Menu.buildFromTemplate([{label:'Window',submenu:[
      {label:'Minimize',click:()=>window.minimize()},
      {label:'Fill / float',click:()=>window.isMaximized()?window.unmaximize():window.maximize()},
      {label:'Resizable',type:'checkbox',checked:true,click:item=>window.setResizable(item.checked)},
      {label:'Maximizable',type:'checkbox',checked:true,click:item=>window.setMaximizable(item.checked)},
      {label:'Veto close',type:'checkbox',click:item=>{vetoClose=item.checked;}},
      {label:'Close',click:()=>window.close()}
    ]},{label:'Demo',submenu:[{label:'Report window identity',click:()=>report({windowId:window.id,contentsId:window.webContents.id,floating})}]}]));
    for (const name of ['minimize','restore','maximize','unmaximize','resized','focus','blur']) window.on(name,()=>report({windowId:window.id,event:name,floating}));
    window.once('closed', () => {
      if (secondWindow === window) secondWindow = null;
      if (floatingWindow === window) floatingWindow = null;
      report({windowId:window.id,event:'closed',floating});
    });
    window.webContents.once('did-finish-load', () => window.show());
    window.loadURL('file:///android_asset/window_shell_demo.html' + (floating ? '?floating=1' : '')).catch(error => {
      report({error:error.message}); if (!window.isDestroyed()) window.destroy();
    });
    return {windowId:window.id, reused:false};
  });
  ipcMain.on('electromux-demo:second-window-close', event => {
    const window = [secondWindow,floatingWindow].find(candidate=>candidate && !candidate.isDestroyed() && event.sender===candidate.webContents);
    if (!window || event.senderFrame !== window.webContents.mainFrame ||
        event.senderFrame.url !== 'file:///android_asset/window_shell_demo.html' + (window===floatingWindow ? '?floating=1' : '')) return;
    window.close();
  });
  ipcMain.handle('electromux-demo:page-scale', (event, level) => {
    if (!trustedOwner(event) || ![-2, 0, 2].includes(level)) throw new Error('Invalid demo scale request');
    if (!binding.probePageZoom(owner, level)) throw new Error('Scaling unavailable');
    return {level, percent: Math.round(100 * Math.pow(1.2, level))};
  });
  ipcMain.handle('electromux-demo:context-menu', (event, point) => {
    if (!trustedOwner(event) || child || picker || !contextMenu) throw new Error('Context menu unavailable');
    if (!point || !Number.isInteger(point.x) || !Number.isInteger(point.y)
        || Math.abs(point.x)>100000 || Math.abs(point.y)>100000) throw new Error('Invalid context-menu position');
    const window=owner, counters=contextState;
    contextMenu.popup({window,x:point.x,y:point.y,callback:()=>{
      counters.callbacks++;
      if(owner===window && !window.isDestroyed()) report({contextMenu:true,closed:true,...counters});
    }});
    return {opened:true};
  });
  ipcMain.handle('electromux-demo:close-context-menu',event=>{
    if(!trustedOwner(event)) throw new Error('Untrusted context menu close');
    contextMenu?.closePopup(owner);return true;
  });
  ipcMain.handle('electromux-demo:browser-dialog-result', (event, value) => {
    if (!trustedOwner(event) || !value || !['alert','confirm'].includes(value.kind)
        || typeof value.accepted!=='boolean') throw new Error('Invalid browser dialog result');
    const result={browserDialog:true,kind:value.kind,accepted:value.accepted};
    report(result);
    return result;
  });
  ipcMain.handle('electromux-demo:browser-selection', (event, selection) => {
    const allowed=new Set(['alpha','beta','gamma','unicode']);
    if (!trustedOwner(event) || !selection || !['single','multiple'].includes(selection.kind)
        || !['input','change'].includes(selection.event) || !Array.isArray(selection.values)
        || selection.values.length>4 || (selection.kind==='single' && selection.values.length!==1)
        || new Set(selection.values).size!==selection.values.length
        || selection.values.some(value=>!allowed.has(value))) throw new Error('Invalid browser selection');
    const result={browserSelection:true,kind:selection.kind,event:selection.event,values:selection.values};
    report(result);
    return result;
  });
  ipcMain.handle('electromux-demo:menu-bar', (event, visible) => {
    if (!trustedOwner(event) || typeof visible!=='boolean') throw new Error('Invalid demo menu request');
    owner.setMenuBarVisibility(visible);reportChrome(owner);return true;
  });
  ipcMain.handle('electromux-demo:title-bar', (event, visible) => {
    if (!trustedOwner(event) || typeof visible !== 'boolean') throw new Error('Invalid demo chrome request');
    demoTitleVisible=visible;
    if(demoMenu)demoMenu.getMenuItemById('show-title').checked=visible;
    const changed=binding.configureDemoTitleBar(owner,process.env.ELECTROMUX_DEMO_NAME || 'Electromux',visible);
    reportChrome(owner);return changed;
  });
  ipcMain.handle('electromux-demo:native-fallback', async event => {
    if (!trustedOwner(event) || child || picker) throw new Error('Native fallback unavailable');
    const window=owner;
    const answer=await dialog.showMessageBox(window, {
      type:'question',title:'Native fallback',
      message:'Standard Electron message box',
      detail:'Caller-provided content and result through dialog.showMessageBox and Electron IPC.',
      buttons:['OK','Cancel'],defaultId:0,cancelId:1,
      checkboxLabel:'Remember this choice',checkboxChecked:false,
    });
    const result={nativeFallback:true,choice:answer.response===0?'ok':'cancel',...answer};
    if(owner===window && !window.isDestroyed() && trustedOwner(event)) report(result);
    return result;
  });
  ipcMain.handle('electromux-demo:save-picker', async event => {
    if (!trustedOwner(event) || child || picker) throw new Error('Save dialog unavailable');
    const window=owner;
    const answer=await dialog.showSaveDialog(window,{title:'Save file',defaultPath:'example.txt',
      filters:[{name:'Text files',extensions:['txt']},{name:'All files',extensions:['*']}],
      properties:['showOverwriteConfirmation']});
    const result={picker:'electron-save',...answer};
    if(owner===window && !window.isDestroyed() && trustedOwner(event)) report(result);
    return result;
  });
  ipcMain.handle('electromux-demo:standard-picker', async (event, directories = false, multiple = false) => {
    if (!trustedOwner(event) || child || picker || (typeof directories !== 'boolean' || typeof multiple !== 'boolean')) throw new Error('File dialog unavailable');
    const window=owner;
    const answer=await dialog.showOpenDialog(window, {
      title:directories?'Select folder':'Open file',buttonLabel:directories?'Select this folder':'Open',properties:[directories?'openDirectory':'openFile',...(multiple?['multiSelections']:[])],
      filters:[{name:'All files',extensions:['*']},{name:'Text files',extensions:['txt','md','json','js','cjs']}],
    });
    const result={picker:'electron-native',...answer};
    if(owner===window && !window.isDestroyed() && trustedOwner(event)) report(result);
    return result;
  });
  ipcMain.handle('electromux-demo:reload-dialog', event => {
    if (!trustedOwner(event)) throw new Error('Untrusted demo sender');
    if (!child || child.isDestroyed()) return false;
    child.webContents.reload();
    return true;
  });
  ipcMain.handle('electromux-demo:cycle-dialog', async event => {
    if (!trustedOwner(event)) throw new Error('Untrusted demo sender');
    const window = child;
    if (!window || window.isDestroyed()) return false;
    window.hide();
    await new Promise(resolve=>setTimeout(resolve,150));
    if (window.isDestroyed() || child!==window) return false;
    window.show();
    return true;
  });
  ipcMain.handle('electromux-demo:session', async (event, action, awake) => {
    if (!trustedOwner(event)) throw new Error('Untrusted demo sender');
    if (action === 'start') {
      sessionId = await app.startAndroidSession({title:'Electromux background session'}, reason => {
        sessionId = undefined;
        sessionAwake = false;
        report({session:sessionState(), reason});
      });
    } else if (action === 'awake') {
      if (typeof awake !== 'boolean' || !sessionId || !app.setAndroidSessionCpuAwake(sessionId, awake))
        throw new Error('No active demo session');
      sessionAwake = awake;
    } else if (action === 'stop') {
      if (sessionId) app.stopAndroidSession(sessionId);
      sessionId = undefined;
      sessionAwake = false;
    } else if (action !== 'inspect') throw new Error('Unknown session action');
    return sessionState();
  });
  ipcMain.handle('electromux-demo:state', event => {
    if (!trustedOwner(event)) throw new Error('Untrusted demo sender');
    const state = window => window && !window.isDestroyed() ?
      {id:window.id,contentsId:window.webContents.id,focused:window.isFocused(),visible:window.isVisible(),
        parent:window.getParentWindow()?.id ?? null,dragging:JSON.parse(binding.windowDraggingState(window)),
        moveEvents:window===child?childMoves:0,movedEvents:window===child?childMoved:0} : null;
    return {owner:state(owner),child:state(child),picker:state(picker),secondWindow:state(secondWindow),floatingWindow:state(floatingWindow),focusEvents:[...focusEvents],contextMenu:{...contextState}};
  });
  ipcMain.handle('electromux-demo:document-save', async event => {
    if (!trustedOwner(event)) throw new Error('Untrusted demo sender');
    const selection = await dialog.showSaveDialog(owner, {
      defaultPath: 'Electromux-saved-sample.txt', presentationHints: {android: {picker: 'document'}}
    });
    if (selection.canceled) return selection;
    const data = Buffer.from('Electromux provider save · café 日本語\n', 'utf8');
    const write = require('node:util').promisify(require('node:fs').writeFile);
    const access = await app.checkAndroidStorageAccess(selection.filePath);
    await write(selection.filePath, data);
    return {...selection, access, bytes: data.length, sha256: require('node:crypto').createHash('sha256').update(data).digest('hex')};
  });
  ipcMain.handle('electromux-demo:document-read', async (event, multiple = false) => {
    if (!trustedOwner(event)) throw new Error('Untrusted demo sender');
    if (typeof multiple !== 'boolean') throw new TypeError('Expected a boolean');
    const selection = await dialog.showOpenDialog(owner, {
      properties: multiple ? ['openFile', 'multiSelections'] : ['openFile'], presentationHints: {android: {picker: 'document'}}
    });
    if (selection.canceled) return selection;
    const read = require('node:util').promisify(require('node:fs').readFile);
    const digest = async filePath => {
      const data = await read(filePath);
      return {bytes: data.length, sha256: require('node:crypto').createHash('sha256').update(data).digest('hex')};
    };
    const reads = [];
    for (const filePath of selection.filePaths)
      reads.push({access: await app.checkAndroidStorageAccess(filePath), first: await digest(filePath), reopened: await digest(filePath)});
    return multiple ? {...selection, reads} : {...selection, ...reads[0]};
  });
  ipcMain.handle('electromux-demo:native-picker', event => {
    if (!trustedOwner(event) || child || picker) throw new Error('Native picker unavailable');
    const window = owner;
    return new Promise(resolve => {
      let token = 0;
      const closed = () => {
        binding.cancelNativePicker(token);
        resolve({picker:'android',canceled:true});
      };
      token = binding.openNativePicker(json => {
        window.off('closed', closed);
        const result = JSON.parse(json);
        if (trustedOwner(event)) report(result);
        resolve(result);
      });
      if (!token) { resolve({picker:'android',error:'Android picker is unavailable or busy'}); return; }
      window.once('closed', closed);
    });
  });
  ipcMain.handle('electromux-demo:picker-open', event => {
    if (!trustedOwner(event)) throw new Error('Untrusted demo sender');
    return openPicker();
  });
  ipcMain.handle('electromux-demo:browse', async (event, directory, hidden) => {
    if (!trustedPicker(event) || typeof directory !== 'string' || directory.length > 4096 ||
        typeof hidden !== 'boolean') throw new Error('Invalid picker request');
    const home = await fs.stat('/data/data/com.termux/files/home').then(() => '/data/data/com.termux/files/home', () => os.homedir());
    const absolute = directory === '~' ? home : directory.startsWith('~/') ? path.resolve(home,directory.slice(2)) : directory;
    if (!path.isAbsolute(absolute)) throw new Error('Expected absolute directory');
    const resolvedPath = await fs.realpath(absolute);
    const entries = await Promise.all((await fs.readdir(resolvedPath,{withFileTypes:true}))
      .filter(entry => hidden || !entry.name.startsWith('.')).map(async entry => {
        const full = path.join(resolvedPath,entry.name);
        const stat = entry.isSymbolicLink() ? await fs.stat(full).catch(() => null) : entry;
        return {name:entry.name,path:full,type:stat?.isDirectory()?'directory':'file'};
      }));
    return {resolvedPath,entries};
  });
  ipcMain.handle('electromux-demo:picker-finish', async (event, selection) => {
    if (!trustedPicker(event)) throw new Error('Untrusted picker sender');
    const window = picker;
    let result = {picker:'te2',canceled:true};
    if (selection !== null) {
      if (typeof selection?.path !== 'string' || !path.isAbsolute(selection.path)) throw new Error('Invalid selection');
      const selectedPath = await fs.realpath(selection.path);
      if (!(await fs.stat(selectedPath)).isFile()) throw new Error('Select a file');
      if (picker !== window || window.isDestroyed() || !trustedPicker(event)) return;
      result = {picker:'te2',canceled:false,path:selectedPath};
    }
    report(result);
    window.close();
  });
  ipcMain.handle('electromux-demo:open', (event, name) => {
    if (!trustedOwner(event)) throw new Error('Untrusted demo sender');
    return openDialog(name);
  });
  ipcMain.handle('electromux-demo:dismiss', event => {
    if (!trustedOwner(event)) throw new Error('Untrusted demo sender');
    return dismissChild();
  });
  binding.setPresentationDemoHandler(name => name === 'ipc-owner' ? openOwner() : openDialog(name));
};
function openDialog(name) {
    if (!Object.hasOwn(examples,name) || !app.isReady() || picker || (child && !child.isDestroyed())) return false;
    const hints = {role:'dialog', ...examples[name], android:demoCorners({...mobile,...examples[name].android})};
    const window = new BrowserWindow({show:false, width:500, height:320,
      title:'TE2-style presentation dialog', presentationHints:hints,
      ...(owner && !owner.isDestroyed() ? {parent:owner,modal:modalExamples.has(name)} : {}),
      webPreferences:{preload:path.join(__dirname,'presentation_demo_preload.cjs'),
        sandbox:true,contextIsolation:true,nodeIntegration:false}});
    if (name === 'blur' && !process.env.ELECTROMUX_DEMO_CORNER_RADIUS && !binding.setDemoBackdrop(window,
      'modal-backdrop { background-color: #0002; backdrop-filter: blur(24px); }')) {
      window.destroy();
      return false;
    }
    window.removeMenu();
    child=window;
    childMoves=childMoved=0;
    window.on('move',()=>childMoves++);
    window.on('moved',()=>childMoved++);
    let choice='close', submittedText;
    const choose = (event,value,text) => {
      if (event.sender !== window.webContents || event.senderFrame !== window.webContents.mainFrame ||
          event.senderFrame.url !== pathToFileURL(path.join(__dirname,'presentation_demo_dialog.html')).href ||
          !['ok','cancel','close'].includes(value)) return;
      if (name === 'bottom' && value === 'ok') {
        if (typeof text !== 'string' || text.length > 4096) return;
        submittedText=text;
      }
      choice=value;window.close();
    };
    ipcMain.on('electromux-demo:choose',choose);
    dismissChild = () => {
      if (!backgroundDismiss.has(name) || window.isDestroyed()) return false;
      choice='background-ipc'; window.close(); return true;
    };
    if (backgroundDismiss.has(name)) installFocusHandoff(window, () => {
      choice='focus-handoff'; window.close();
    });
    window.once('closed',()=>{
      ipcMain.removeListener('electromux-demo:choose',choose);
      if(child===window) { child=null; dismissChild=()=>false; }
      report({example:name,choice,modal:!!owner && modalExamples.has(name),
        ...(choice==='ok' && submittedText!==undefined ? {text:submittedText} : {})});
    });
    let initialLoad=true;
    window.webContents.on('did-finish-load',async()=>{
      if (window.webContents.getURL() !== pathToFileURL(path.join(__dirname,'presentation_demo_dialog.html')).href) return;
      try {
        await window.webContents.executeJavaScript('window.configurePresentation('+JSON.stringify({name,hints,cornerRadius:hints.android.cornerRadius})+')');
        if(initialLoad) { initialLoad=false; window.show(); }
      } catch(error) {report({error:error.message});window.destroy();}
    });
    window.loadFile(path.join(__dirname,'presentation_demo_dialog.html')).catch(error=>{
      report({error:error.message});window.destroy();
    });
    return true;
}

function trustedPicker(event) {
  return picker && !picker.isDestroyed() && event.sender === picker.webContents &&
    event.senderFrame === picker.webContents.mainFrame &&
    event.senderFrame.url === pathToFileURL(path.join(__dirname,'picker_demo.html')).href;
}
function openPicker() {
  if (!owner || owner.isDestroyed() || picker || child) return false;
  const window = new BrowserWindow({show:false,parent:owner,modal:true,width:540,height:600,
    title:'TE2 filesystem picker',presentationHints:{role:'dialog',placement:'bottom-center',
      animation:{enter:'pop-up-from-bottom',exit:'pop-down-to-bottom'},android:demoCorners(mobile)},
    webPreferences:{preload:path.join(__dirname,'picker_demo_preload.cjs'),
      sandbox:true,contextIsolation:true,nodeIntegration:false}});
  window.removeMenu();
  picker=window;
  window.once('closed',()=>{ if(picker===window)picker=null; });
  window.webContents.once('did-finish-load',()=>window.show());
  window.loadFile(path.join(__dirname,'picker_demo.html')).catch(error=>{
    report({error:error.message});window.destroy();
  });
  return true;
}
