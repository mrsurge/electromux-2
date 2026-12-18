// Android extension validation using the real Electron constructors and lifecycle.
const {app, BrowserWindow} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  const result = {success:false, pid:process.pid};
  const directory = path.join(app.getPath('userData'), 'electromux-presentation-options-test');
  fs.mkdirSync(directory, {recursive:true});
  const write = () => fs.writeFileSync(path.join(directory,'result.json'), JSON.stringify(result));
  try {
    const count = BrowserWindow.getAllWindows().length;
    for (const cornerRadius of [-1, 257, NaN, Infinity, '12', null, {}, []]) {
      assert.throws(() => new BrowserWindow({show:false,
        presentationHints:{android:{cornerRadius}}}), /presentationHints/);
      assert.equal(BrowserWindow.getAllWindows().length, count);
    }
    result.invalidRadiiRejected = 8;
    const dragBinding=process._linkedBinding('electromux_window_surface_probe');
    for (const overscroll of [null, undefined, false, 0, {}, [], 'always', '']) {
      assert.throws(()=>new BrowserWindow({show:false,
        presentationHints:{android:{overscroll}}}), /presentationHints/);
      assert.equal(BrowserWindow.getAllWindows().length,count);
    }
    result.invalidOverscrollRejected=8;
    for (const overscroll of [undefined, 'auto', 'none']) {
      const window=new BrowserWindow({show:false,presentationHints:{android:
        overscroll===undefined ? {} : {overscroll}}});
      const state=JSON.parse(dragBinding.windowDraggingState(window));
      assert.equal(state.overscroll,overscroll ?? 'auto');
      assert.equal(state.overScrollMode,overscroll==='none' ? 2 : 1);
      window.destroy();
    }
    result.overscrollModes=true;

    const invalidDragging=[0,1,null,undefined,'true',{},[],NaN];
    for (const draggable of invalidDragging) {
      assert.throws(()=>new BrowserWindow({show:false,
        presentationHints:{android:{draggable}}}), /presentationHints/);
      assert.equal(BrowserWindow.getAllWindows().length,count);
    }
    result.invalidDraggingRejected=invalidDragging.length;
    for (const android of [{},{draggable:false},{draggable:true}]) {
      const window=new BrowserWindow({show:false,presentationHints:{android}});
      assert.equal(JSON.parse(dragBinding.windowDraggingState(window)).enabled,android.draggable===true);
      const closed=new Promise(resolve=>window.once('closed',resolve));
      window.destroy();await closed;
    }
    result.draggingDefaultFalseAndBooleans=true;
    const invalidTimings = [-1,60001,NaN,Infinity,null,true,{},[], '0x','0.001x','101x','-2x','2s','NaNms','abc'];
    for (const animationTiming of invalidTimings) {
      assert.throws(() => new BrowserWindow({show:false,
        presentationHints:{animation:'none',animationTiming}}), /presentationHints/);
      assert.equal(BrowserWindow.getAllWindows().length, count);
    }
    assert.throws(() => new BrowserWindow({show:false,
      presentationHints:{animation:'system',animationTiming:'2x'}}), /presentationHints/);
    result.invalidTimingsRejected = invalidTimings.length + 1;
    const validTimings = ['system','1x','2x','0.5x','0.01x','100x',150,'150','150ms',0,'0ms',' 150ms ',60000];
    for (const animationTiming of validTimings) {
      const window = new BrowserWindow({show:false,
        presentationHints:{animation:'none',animationTiming}});
      const done = new Promise(resolve=>window.once('closed',resolve));
      window.destroy(); await done;
    }
    result.acceptedTimings = validTimings;
    const timed = new BrowserWindow({show:false, width:400, height:240,
      presentationHints:{animation:{enter:'fade',exit:'fade'},animationTiming:150,
        android:{cornerRadius:12}}});
    await timed.loadFile(path.join(__dirname,'index.html'));
    assert.equal(await timed.webContents.executeJavaScript('document.title'), 'Timing validation');
    timed.show();
    await new Promise(resolve=>setTimeout(resolve,400));
    const timedClosed = new Promise(resolve=>timed.once('closed',resolve));
    timed.close(); await timedClosed;
    await new Promise(resolve=>setTimeout(resolve,300));
    result.fixedNumericDurationBothPhases = true;


    for (const cornerRadius of [0, 12, 256]) {
      const window = new BrowserWindow({show:false,
        presentationHints:{animation:'none', android:{cornerRadius}}});
      const cancel = event => event.preventDefault();
      window.once('close', cancel);
      window.close();
      assert.equal(window.isDestroyed(), false);
      let closed = 0;
      const done = new Promise(resolve => window.once('closed', () => {closed++;resolve();}));
      window.close();
      await done;
      assert.equal(window.isDestroyed(), true);
      assert.equal(closed, 1);
    }
    assert.equal(BrowserWindow.getAllWindows().length, count);
    result.acceptedRadii = [0,12,256];
    result.closeCancellation = true;
    result.success = true;
  } catch (error) { result.error = String(error.stack); }
  write();
});
