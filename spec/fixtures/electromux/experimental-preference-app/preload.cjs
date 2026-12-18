const {contextBridge}=require('electron');
const {hasSwitch}=process._linkedBinding('electron_common_command_line');
contextBridge.exposeInMainWorld('experimentProbe',{
 enabled:()=>hasSwitch('enable-experimental-web-platform-features')
});
