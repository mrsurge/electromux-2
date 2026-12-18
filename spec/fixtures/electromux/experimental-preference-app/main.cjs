const {app,BrowserWindow}=require('electron');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
app.on('window-all-closed',()=>{});
const report={success:false,phase:'starting',checks:[]},windows=[];
const directory=path.join(app.getPath('userData'),'electromux-experimental-preference-test');
fs.mkdirSync(directory,{recursive:true});
const write=()=>fs.writeFileSync(path.join(directory,'result.json'),JSON.stringify(report,null,2));
const savedEnvironment=process.env.ELECTROMUX_FAIL_UNSUPPORTED;
const hadSwitch=app.commandLine.hasSwitch('fail-unsupported');
const savedSwitch=app.commandLine.getSwitchValue('fail-unsupported');
const reset=()=>{app.commandLine.removeSwitch('fail-unsupported');delete process.env.ELECTROMUX_FAIL_UNSUPPORTED;};
const create=prefs=>{const w=new BrowserWindow({show:false,webPreferences:prefs});windows.push(w);return w;};
const optional={experimentalFeatures:true,webviewTag:true,devTools:true,backgroundThrottling:false,unknownPreferenceProbe:true};
app.whenReady().then(async()=>{
 try{
  reset();
  for(const name of Object.keys(optional))assert.throws(()=>create({[name]:optional[name]}),/not supported yet/);
  report.checks.push('default strict mode rejects optional unsupported preferences');write();
  process.env.ELECTROMUX_FAIL_UNSUPPORTED='false';
  let w=create(optional);await w.loadURL('data:text/html,<title>Environment relaxed</title>');
  assert.equal(w.webContents.getLastWebPreferences().experimentalFeatures,false);w.destroy();
  report.checks.push('environment false accepts optional settings with effective experiments false');write();
  process.env.ELECTROMUX_FAIL_UNSUPPORTED='true';app.commandLine.appendSwitch('fail-unsupported','false');
  w=create(optional);await w.loadURL('data:text/html,<title>Flag relaxed overrides environment</title>');w.destroy();
  report.checks.push('explicit false flag overrides true environment');write();
  process.env.ELECTROMUX_FAIL_UNSUPPORTED='false';app.commandLine.appendSwitch('fail-unsupported','true');
  assert.throws(()=>create({devTools:true}),/not supported yet/);
  app.commandLine.appendSwitch('fail-unsupported');assert.throws(()=>create({devTools:true}),/not supported yet/);
  report.checks.push('explicit true and bare flag override false environment');write();
  app.commandLine.appendSwitch('fail-unsupported','invalid');assert.throws(()=>create({}),/must be true or false/);
  app.commandLine.removeSwitch('fail-unsupported');process.env.ELECTROMUX_FAIL_UNSUPPORTED='invalid';assert.throws(()=>create({}),/must be true or false/);
  report.checks.push('invalid policy values reject');write();
  process.env.ELECTROMUX_FAIL_UNSUPPORTED='false';
  for(const prefs of [{partition:'in-memory-private'},{session:{}},{nodeIntegration:true},{nodeIntegrationInWorker:true},{nodeIntegrationInSubFrames:true},{javascript:false},{devTools:false},{offscreen:true},{sandbox:'false'},{preload:'relative.cjs'}])assert.throws(()=>create(prefs));
  for(const v of ['true',0,null])assert.throws(()=>create({experimentalFeatures:v}),/must be a boolean/);
  report.checks.push('relaxed mode retains isolation/runtime and malformed argument guards');write();
  app.commandLine.appendSwitch('fail-unsupported','false');
  w=create({...optional,sandbox:false,contextIsolation:true,nodeIntegration:false,preload:path.join(__dirname,'preload.cjs')});
  for(let round=0;round<2;round++){
   await w.loadURL('data:text/html,<title>Experimental preference no-op</title>');
   assert.equal(await w.webContents.executeJavaScript('experimentProbe.enabled()'),false);
   assert.equal(w.webContents.getLastWebPreferences().experimentalFeatures,false);
  }
  report.checks.push('relaxed true preference does not add actual renderer experimental switch across navigation');
  report.success=true;report.phase='complete';write();
 }catch(e){report.error=e.stack;report.phase='failed';write();}
 finally{
  for(const w of windows)if(!w.isDestroyed())w.destroy();
  app.commandLine.removeSwitch('fail-unsupported');if(hadSwitch)app.commandLine.appendSwitch('fail-unsupported',savedSwitch);
  if(savedEnvironment===undefined)delete process.env.ELECTROMUX_FAIL_UNSUPPORTED;else process.env.ELECTROMUX_FAIL_UNSUPPORTED=savedEnvironment;
  app.exit(report.success?0:1);
 }
});
