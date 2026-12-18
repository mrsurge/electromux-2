const {app,BrowserWindow,Menu}=require('electron');
const fs=require('node:fs');
const path=require('node:path');
app.whenReady().then(()=>{
  const window=new BrowserWindow({width:600,height:700,webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false}});
  const observations=[];
  window.webContents.on('context-menu',(_event,params)=>{
    const entry={x:params.x,y:params.y,pageURL:params.pageURL,linkURL:params.linkURL,
      linkText:params.linkText,srcURL:params.srcURL,mediaType:params.mediaType,
      selectionText:params.selectionText,isEditable:params.isEditable,
      editFlags:params.editFlags,menuSourceType:params.menuSourceType,
      frameMatches:params.frame===window.webContents.mainFrame};
    observations.push(entry);
    const save=()=>{
      fs.writeFileSync(path.join(app.getPath('userData'),'context-menu-events.json'),JSON.stringify(observations,null,2));
      window.webContents.executeJavaScript('document.querySelector("pre").textContent='+JSON.stringify(JSON.stringify(observations,null,2))).catch(()=>{});
    };
    save();
    Menu.buildFromTemplate([{label:'Confirm native event',click:()=>{entry.clicked=true;save();}},{label:'Disabled',enabled:false}])
      .popup({window,...(params.selectionText ? {} : {x:params.x,y:params.y}),frame:params.frame,callback:()=>{entry.closed=true;if(!window.isDestroyed())save();}});
  });
  window.loadFile(path.join(__dirname,'index.html'));
});
