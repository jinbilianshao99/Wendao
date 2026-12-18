'use strict';
const {contextBridge,ipcRenderer}=require('electron');
contextBridge.exposeInMainWorld('world',Object.freeze({query:()=>ipcRenderer.invoke('world:query'),act:(action,payload,tick,revision)=>ipcRenderer.invoke('world:act',action,payload,tick,revision),onStatus:cb=>{const h=(_event,data)=>cb(data);ipcRenderer.on('world:status',h);return ()=>ipcRenderer.removeListener('world:status',h)}}));
