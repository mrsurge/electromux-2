const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('menuNavigationTest',{
 open:kind=>ipcRenderer.invoke('menu-nav:open',kind),
 inspect:()=>ipcRenderer.invoke('menu-nav:inspect'),
 mutate:()=>ipcRenderer.invoke('menu-nav:mutate'),
 close:()=>ipcRenderer.invoke('menu-nav:close')
});
