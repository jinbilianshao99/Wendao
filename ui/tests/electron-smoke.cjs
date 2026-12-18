// Test entry only, executed by Electron. Renderer, preload, transport and C++ worker are unmodified.
'use strict';
const {app,BrowserWindow}=require('electron'),fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'wendao-gui-'));app.setPath('userData',dir);require('../desktop/main.cjs');
const wait=t=>new Promise(r=>setTimeout(r,t));let win;
async function until(fn,label){const end=Date.now()+25000;let last;while(Date.now()<end){try{last=await fn();if(last)return last}catch(e){last=e.message}await wait(45)}throw Error('超时：'+label+'，最后值：'+String(last))}
const js=code=>win.webContents.executeJavaScript(code,true);
const click=async(label)=>{await until(()=>js(`(() => {const b=[...document.querySelectorAll('button')].find(x=>x.textContent.trim()===${JSON.stringify(label)} && !x.disabled);if(!b)return false;b.click();return true;})()`),label)};
const feedback=word=>until(()=>js(`document.querySelector('.feedback')?.textContent.includes(${JSON.stringify(word)})`),word);
async function key(k){win.webContents.sendInputEvent({type:'keyDown',keyCode:k});if(k==='Enter'||k==='Space')win.webContents.sendInputEvent({type:'char',keyCode:k==='Enter'?'\r':' '});win.webContents.sendInputEvent({type:'keyUp',keyCode:k});await wait(14)}
async function tabTo(expr){for(let i=0;i<200;i++){if(await js(`(a=>!!a&&(${expr}))(document.activeElement)`))return;await key('Tab')}throw Error('不能仅通过 Tab 到达：'+expr)}
async function keyButton(label){await tabTo(`a.tagName==='BUTTON'&&a.textContent.trim()===${JSON.stringify(label)}`);await key('Enter')}
(async()=>{
 await app.whenReady();win=await until(()=>BrowserWindow.getAllWindows()[0],'窗口');
 if(process.env.ASC_UI_VIEWPORT){const [width,height]=process.env.ASC_UI_VIEWPORT.split('x').map(Number);win.webContents.debugger.attach('1.3');await win.webContents.debugger.sendCommand('Emulation.setDeviceMetricsOverride',{width,height,deviceScaleFactor:1,mobile:false});console.log('VIEWPORT '+width+'x'+height);}
 await until(()=>js("document.querySelector('h1')?.textContent.includes('问道苍生')"),'渲染器加载');console.log('WINDOW_OK');await feedback('已同步');
 await click('新建旅程');await feedback('新建旅程已提交');await click('采药');await feedback('采药已提交');
 await click('修炼');await feedback('修炼已提交');await click('人物');await until(()=>js("document.body.innerText.includes('同地人物')"),'人物页');
 await click('手记');await until(()=>js("document.body.innerText.includes('可见事件')"),'手记页');await click('山河');
 win.focus();win.webContents.focus();await tabTo("a===document.querySelector('select')");
 const oldRegion=await js('window.world.query().then(r=>r.snapshot.player.region)');await key('Home');await key('Down');
 await until(()=>js("!![...document.querySelectorAll('button')].find(b=>b.textContent==='前往此地'&&!b.disabled)"),'键盘选中可达邻区');await keyButton('前往此地');await feedback('出发已提交');assert.notEqual(await js('window.world.query().then(r=>r.snapshot.player.region)'),oldRegion);
 await keyButton('手记');await until(()=>js("document.body.innerText.includes('可见事件')"),'键盘打开手记');
 await tabTo("a.tagName==='SUMMARY'&&a.textContent.includes('行囊')");if(!await js("document.querySelector('.toolbar details').open"))await key('Enter');
 await keyButton('保存');await keyButton('确认存档');await feedback('存档已提交');const at=await js("window.world.query().then(r=>r.snapshot.tick)");
 await click('观望 1 日');await feedback('观望已提交');await click('读取');await click('确认读档');await feedback('读档已提交');assert.equal(await js("window.world.query().then(r=>r.snapshot.tick)"),at);
 assert.equal(await js("typeof window.require"),'undefined');await keyButton('低动态模式：关');assert.equal(await js("document.querySelector('.shell').classList.contains('reduce')"),true);console.log('KEYBOARD_OK map→neighbor→move→journal→save+confirm→reduced-motion');
 await until(()=>js("!!document.querySelector('.mapMode')"),'地图回来');console.log('MAP_MODE '+await js("document.querySelector('.mapMode')?.textContent"));
 if(process.env.ASC_UI_SCREENSHOT){await js("document.querySelector('.toolbar details').open=false; const b=[...document.querySelectorAll('button')].find(x=>x.textContent==='收起指引'); if(b)b.click();window.scrollTo(0,0)");const dbg=win.webContents.debugger;if(!dbg.isAttached())dbg.attach('1.3');try{await dbg.sendCommand('Emulation.setDeviceMetricsOverride',{width:1340,height:940,deviceScaleFactor:1,mobile:false});await js('new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r)))');const image=await dbg.sendCommand('Page.captureScreenshot',{format:'png',fromSurface:true,captureBeyondViewport:true});fs.writeFileSync(process.env.ASC_UI_SCREENSHOT,Buffer.from(image.data,'base64'))}finally{dbg.detach()}}
 console.log('GUI_OK Electron '+process.versions.electron+'; sandboxed renderer→C++ worker→SQLite: new/gather/practice/move/journal/save/advance/load verified.');app.exit(0)
})().catch(async e=>{console.error(e);if(win)try{console.error('UI_DIAGNOSTIC',await js("JSON.stringify({feedback:document.querySelector('.feedback')?.textContent,active:document.activeElement?.textContent?.slice(0,60),map:document.querySelector('.mapMode')?.textContent,choice:document.querySelector('select')?.value})"))}catch{}app.exit(1)});app.on('quit',()=>{try{fs.rmSync(dir,{recursive:true,force:true})}catch{}});
