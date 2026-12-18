// Narrow bundled-demo capability; user applications retain their own preloads.
const {contextBridge, ipcRenderer} = require('electron');
contextBridge.exposeInMainWorld('presentationOwner', {
  session: (action, awake) => ipcRenderer.invoke('electromux-demo:session', action, awake),
  openSecondWindow: (floating = false) => ipcRenderer.invoke('electromux-demo:second-window', floating),
  setPageScale: level => ipcRenderer.invoke('electromux-demo:page-scale', level),
  contextMenu: point => ipcRenderer.invoke('electromux-demo:context-menu',point),
  closeContextMenu: () => ipcRenderer.invoke('electromux-demo:close-context-menu'),
  browserDialogResult: result => ipcRenderer.invoke('electromux-demo:browser-dialog-result',result),
  browserSelection: selection => ipcRenderer.invoke('electromux-demo:browser-selection',selection),
  setMenuBarVisible: visible => ipcRenderer.invoke('electromux-demo:menu-bar',visible),
  onChromeState: callback => ipcRenderer.on('electromux-demo:chrome-state',(_event,state)=>callback(state)),
  setTitleBarVisible: visible => ipcRenderer.invoke('electromux-demo:title-bar',visible),
  nativeFallback: () => ipcRenderer.invoke('electromux-demo:native-fallback'),
  open: name => ipcRenderer.invoke('electromux-demo:open', name),
  reloadDialog: () => ipcRenderer.invoke('electromux-demo:reload-dialog'),
  cycleDialogVisibility: () => ipcRenderer.invoke('electromux-demo:cycle-dialog'),
  inspect: () => ipcRenderer.invoke('electromux-demo:state'),
  savePicker: () => ipcRenderer.invoke('electromux-demo:save-picker'),
  standardPicker: (directories = false, multiple = false) => ipcRenderer.invoke('electromux-demo:standard-picker', directories, multiple),
  saveDocument: () => ipcRenderer.invoke('electromux-demo:document-save'),
  documentPicker: (multiple = false) => ipcRenderer.invoke('electromux-demo:document-read', multiple),
  nativePicker: () => ipcRenderer.invoke('electromux-demo:native-picker'),
  openPicker: () => ipcRenderer.invoke('electromux-demo:picker-open'),
  dismiss: () => ipcRenderer.invoke('electromux-demo:dismiss'),
  onResult: callback => {
    ipcRenderer.on('electromux-demo:result', (_event, result) => callback(result));
  }
});
