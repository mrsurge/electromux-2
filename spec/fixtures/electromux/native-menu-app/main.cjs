// Same ordinary Electron app for stock desktop and Android menu-model checks.
const {app,BrowserWindow,Menu,MenuItem}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const report={success:false,platform:process.platform,electron:process.versions.electron,checks:[]};
app.whenReady().then(()=>{
  let window;
  try {
    if(process.platform==='android') {
      for(const presentationHints of [null,[],{classes:'bad'},{classes:['two words']},{style:{padding:4}}])
        assert.throws(()=>new MenuItem({label:'Invalid metadata',presentationHints}),TypeError);
      report.checks.push('android-menu-style-metadata-validation');
    }
    const calls=[];
    const click=(item,focused,event)=>calls.push({id:item.id,checked:item.checked,event});
    const menu=Menu.buildFromTemplate([{label:'File',submenu:[
      {id:'hello',label:'Hello',click},
      {id:'check',label:'Check',type:'checkbox',click},
      {type:'separator'},
      {id:'a',label:'A',type:'radio',click},{id:'b',label:'B',type:'radio',click},
      {type:'separator'},
      {id:'disabled',label:'Disabled',enabled:false},
      {id:'hidden',label:'Hidden',visible:false},
      {label:'Nested',submenu:[{id:'nested',label:'Nested action',click}]}
    ]}]);
    assert(menu instanceof Menu);assert(menu.items[0] instanceof MenuItem);
    assert.equal(menu.getMenuItemById('nested').label,'Nested action');
    assert.equal(menu.getMenuItemById('disabled').enabled,false);
    assert.equal(menu.getMenuItemById('hidden').visible,false);
    report.checks.push('actual-model-types-nested-lookup-state');
    const sub=menu.items[0].submenu;
    const activate=id=>sub._activate(menu.getMenuItemById(id).commandId);
    activate('check');assert.equal(menu.getMenuItemById('check').checked,true);
    activate('check');assert.equal(menu.getMenuItemById('check').checked,false);
    sub._menuWillShow();assert.equal(menu.getMenuItemById('a').checked,true);
    activate('b');assert.equal(menu.getMenuItemById('a').checked,false);
    assert.equal(menu.getMenuItemById('b').checked,true);
    assert.deepEqual(calls.map(c=>c.id),['check','check','b']);
    assert(calls.every(c=>typeof c.event.triggeredByAccelerator==='boolean'));
    report.checks.push('original-checkbox-radio-activation-callbacks');
    const hello=menu.getMenuItemById('hello');
    hello.label='Updated';hello.enabled=false;hello.visible=false;
    assert.strictEqual(menu.getMenuItemById('hello'),hello);
    assert.equal(hello.label,'Updated');assert.equal(hello.enabled,false);assert.equal(hello.visible,false);
    const appended=new MenuItem({id:'append',label:'Appended'});menu.append(appended);
    assert.strictEqual(menu.items.at(-1),appended);
    const ordered=Menu.buildFromTemplate([{id:'later',label:'Later'},{id:'earlier',label:'Earlier',before:['later']}]);
    assert.deepEqual(ordered.items.map(i=>i.id),['earlier','later']);
    report.checks.push('mutable-original-items-append-template-order');
    Menu.setApplicationMenu(menu);assert.strictEqual(Menu.getApplicationMenu(),menu);
    window=new BrowserWindow({show:false,width:400,height:300});
    window.setMenu(menu);window.setMenuBarVisibility(false);assert.equal(window.isMenuBarVisible(),false);
    window.setMenuBarVisibility(true);assert.equal(window.isMenuBarVisible(),true);
    assert.throws(()=>window.setMenu({}),/Menu|menu/);
    assert.throws(()=>Menu.setApplicationMenu({}),/menu/);
    window.removeMenu();assert.equal(window.isMenuBarVisible(),false);
    Menu.setApplicationMenu(null);assert.equal(Menu.getApplicationMenu(),null);
    report.checks.push('application-per-window-menu-visibility-remove-validation');
    report.success=true;
  } catch(error) {report.error=String(error.stack);}
  finally {if(window&&!window.isDestroyed())window.destroy();}
  const output=path.join(app.getPath('userData'),'electromux-native-menu-test');
  fs.mkdirSync(output,{recursive:true});fs.writeFileSync(path.join(output,'result.json'),JSON.stringify(report,null,2));
  console.log('ELECTROMUX_MENU_RESULT '+JSON.stringify(report));app.exit(report.success?0:1);
});
