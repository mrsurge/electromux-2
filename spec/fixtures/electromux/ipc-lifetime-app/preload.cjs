const {contextBridge, ipcRenderer} = require('electron');
const contextId = process.contextId;
const requests = new Map();
const received = [];
const settled = [];
ipcRenderer.on('lifetime:message', (_event, value) => received.push(value));
contextBridge.exposeInMainWorld('lifetimeProbe', {
  snapshot: () => ({contextId, received: received.slice(), settled: settled.slice()}),
  begin: id => {
    const promise = ipcRenderer.invoke('lifetime:hold', id, contextId);
    requests.set(id, promise);
    promise.then(value => {
      settled.push({id, value});
      ipcRenderer.send('lifetime:settled', id, contextId);
    }, error => {
      settled.push({id, error: String(error)});
      ipcRenderer.send('lifetime:settled', id, contextId);
    });
  },
  result: id => {
    ipcRenderer.send('lifetime:awaiting', id, contextId);
    return requests.get(id);
  },
  captureReply: id => ipcRenderer.send('lifetime:capture-reply', id, contextId),
  echo: value => ipcRenderer.invoke('lifetime:echo', value)
});
