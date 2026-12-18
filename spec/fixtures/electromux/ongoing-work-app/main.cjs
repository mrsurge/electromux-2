const { app, Notification } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const path = require('node:path');

app.whenReady().then(async () => {
  const request = path.join(__dirname, 'request');
  const result = path.join(__dirname, 'result.json');
  const events = [];
  const tokens = {};
  const timers = {};
  let ordinary;
  for (;;) {
    let action;
    try { action = (await fs.readFile(request, 'utf8')).trim(); }
    catch (error) { if (error.code !== 'ENOENT') throw error; }
    if (action !== undefined) {
      await fs.unlink(request);
      let row;
      try {
        if (action === 'ordinary') {
          assert.throws(() => app.startAndroidOngoingWork({title:'Invalid', timeoutMs:0}, () => {}));
          ordinary = new Notification({title:'Electromux ordinary test'});
          ordinary.show();
        } else if (['first','second','manual','timeout'].includes(action)) {
          ordinary?.close();
          const name = action;
          tokens[name] = app.startAndroidOngoingWork({
            title: 'Electromux work · '+name, body: 'Stop cancels only this test job',
            timeoutMs: name === 'timeout' ? 1800 : 300000
          }, reason => {
            clearInterval(timers[name]);
            delete timers[name];
            events.push({name,reason});
          });
          timers[name] = setInterval(() => {}, 100);
        } else if (action.startsWith('finish-')) {
          const name = action.slice(7);
          clearInterval(timers[name]);
          delete timers[name];
          assert.equal(app.finishAndroidOngoingWork(tokens[name]), ['first','second'].includes(name));
          assert.equal(app.finishAndroidOngoingWork(tokens[name]), false);
        } else assert.equal(action,'inspect');
        row = {pid:process.pid, events:[...events], running:Object.keys(timers), tokens:{...tokens}};
      } catch (error) { row = {error:error.stack}; }
      await fs.writeFile(result+'.tmp',JSON.stringify(row));
      await fs.rename(result+'.tmp',result);
    }
    await new Promise(resolve=>setTimeout(resolve,150));
  }
});
