/* Invoke native Electron: ASC_RELEASE_ROOT=<extracted-dir> electron --ozone-platform=headless --disable-gpu real_window_qa.cjs.
Operates real DOM controls; reads published read-only query to verify simulator effects. Does not dispatch through world.act. */
'use strict';
const {app,BrowserWindow}=require('electron'),assert=require('node:assert/strict'),fs=require('node:fs'),os=require('node:os'),path=require('node:path');
const root=path.resolve(process.env.ASC_RELEASE_ROOT),dir=fs.mkdtempSync(path.join(os.tmpdir(),'wendao-pub-gui-'));app.setPath('userData',dir);require(path.join(root,'ui/desktop/main.cjs'));
let win;const checks=[];const wait=t=>new Promise(r=>setTimeout(r,t));
async function until(predicate,label,timeout=16000){let l;for(let end=Date.now()+timeout;Date.now()<end;){try{l=await predicate();if(l)return l;}catch(e){l=e.message}await wait(40)}throw Error('Timeout: '+label+' ('+JSON.stringify(l)+')')}
const js=x=>win.webContents.executeJavaScript(x,true);
const snap=()=>js('window.world.query().then(i=>i.snapshot)');
async function click(label,regex=false){const literal=JSON.stringify(label);await until(()=>js(`(()=>{let b=Array.from(document.querySelectorAll('button')).find(x=>!x.disabled && x.getClientRects().length && ${regex?'new RegExp('+literal+').test(x.textContent.trim())':'x.textContent.trim()==='+literal});if(!b)return false;b.click();return true})()`),label)}
async function tickButton(label,pred,regex=false){await click(label,regex);return until(async()=>{const s=await snap();return pred(s)?s:null},label+' updates live state')}
async function screenshot(name){
 const dir=process.env.ASC_CAPTURES;if(!dir)return;fs.mkdirSync(dir,{recursive:true});
 const c=win.webContents.debugger;if(!c.isAttached())c.attach('1.3');
 const {data}=await c.sendCommand('Page.captureScreenshot',{format:'png',fromSurface:true});fs.writeFileSync(path.join(dir,name+'.png'),Buffer.from(data,'base64'))
}
(async()=>{await app.whenReady();win=await until(()=>BrowserWindow.getAllWindows()[0],'desktop created');const dbg=win.webContents.debugger;dbg.attach('1.3');await dbg.sendCommand('Emulation.setDeviceMetricsOverride',{width:1366,height:768,deviceScaleFactor:1,mobile:false});
 await until(()=>js("document.querySelector('h1')?.textContent.includes('问道苍生')"),'real renderer');
 await until(async()=>{const s=await snap();return s?.market&&s?.combat&&s?.favor&&s?.paths?.length===3},'real new worker handshakes');
 assert.equal(await js("typeof window.require"),'undefined');checks.push('真实 renderer 连接独立 C++ worker；node 未暴露');
 const s0=await snap();await click('新建旅程');await until(()=>js("document.querySelector('.feedback')?.textContent.includes('新建旅程已提交')"),'fresh journey');const start=await snap();
 await screenshot('opening-1366x768');
 await click('药市');let s=await snap(),m=s.market;
 if(m.herbs<2){while(m.herbs<2){const before=m;const y=await tickButton('购入晨露草',n=>n.market.herbs===before.herbs+1);assert.equal(y.market.coins,before.coins-before.quotes.herb.buy);m=y.market;}}
 const before=await snap();s=await tickButton('开炉炼丹',n=>n.market.elixirs===before.market.elixirs+1);assert.equal(s.market.herbs,before.market.herbs-2);m=s.market;
 s=await tickButton('卖出丹药',n=>n.market.elixirs===m.elixirs-1);assert.equal(s.market.coins,m.coins+m.quotes.elixir.sell);await screenshot('market-1366x768');checks.push('药市真实控件：买二草、炼丹、售丹，逐份核对前后余额及行囊');
 await click('论剑');const old=await snap();s=await tickButton('发起切磋',n=>n.combat.active);assert.ok(s.combat.round>=0);const r=s.combat.round;
 async function move(id,pred){await until(()=>js(`(()=>{const b=document.querySelector('button[data-move="${id}"]');if(!b||b.disabled)return false;b.click();return true;})()`),'move '+id);return until(async()=>{const z=await snap();return pred(z)?z:null},'move commits '+id)}
 s=await move('strike',n=>!n.combat.active||n.combat.round>r);await screenshot('duel-1366x768');if(s.combat.active)s=await move('yield',n=>!n.combat.active);assert.equal(s.combat.finished,old.combat.finished+1);assert.ok(s.player.alive);checks.push('论剑真实控件：挑战、出手并结算，无强制致死');
 await click('山河');const original=(await snap()).player.region;
 const opts=await js("Array.from(document.querySelectorAll('select option')).map(x=>({val:x.value,label:x.textContent}))");let moved=false;
 for(const o of opts){
  const changed=await js(`(()=>{const sel=[...document.querySelectorAll('select')].find(e=>[...e.options].some(i=>i.value===${JSON.stringify(o.val)}));if(!sel)return false;sel.value=${JSON.stringify(o.val)};sel.dispatchEvent(new Event('change',{bubbles:true}));return true;})()`);if(!changed)continue;
  const button=await js("!![...document.querySelectorAll('button')].find(x=>x.textContent.trim()==='前往此地'&&!x.disabled)");
  if(!button)continue;await click('前往此地');try{await until(async()=>(await snap()).player.region!==original,'move',1000);moved=true;break}catch{}
 }
 assert.ok(moved,'live reachable neighbor selected through map/list');const travel=await snap();s=await tickButton('修炼',n=>n.player.progress>travel.player.progress);checks.push('行旅真实控件：选择邻区、移动、修炼；地图/角色更新');
 const overflow=await js("document.documentElement.scrollWidth-document.documentElement.clientWidth");assert.ok(overflow<=2,'desktop page horizontal overflow: '+overflow);
 if(process.env.ASC_QA_WINDOW_REPORT)fs.writeFileSync(process.env.ASC_QA_WINDOW_REPORT,JSON.stringify({electron:process.versions.electron,viewport:'1366x768',start_seed:start.seed,final_tick:s.tick,final_hash:s.hash,checks},null,2));
 console.log('WINDOW_ROUTE_GATE_PASS',JSON.stringify(checks));app.exit(0)
})().catch(async e=>{console.error('WINDOW_ROUTE_GATE_FAIL',e.stack);if(win)try{console.error((await js("document.body.innerText")).slice(0,2500));await screenshot('failed-1366x768')}catch{}app.exit(1)});app.on('quit',()=>{try{fs.rmSync(dir,{recursive:true,force:true})}catch{}});
