/*
 * Start exactly the Chinese shell launcher using bundled Linux Electron and an isolated user data dir.
 * Ozone headless replaces a physical X screen on build machines only. The DevTools test channel is a private
 * inherited FD pair, not a listening port. Does not bypass Electron sandbox or change any packaged file.
 * node tools/qa08/coordinate-input.cjs /path/to/extracted/release give (or guide)
 */
'use strict';
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),cp=require('node:child_process'),assert=require('node:assert/strict');
const root=path.resolve(process.argv[2]),tmp=process.argv[4]||fs.mkdtempSync(path.join(os.tmpdir(),'qa07-electron-')),delay=t=>new Promise(r=>setTimeout(r,t));const env={...process.env,DISPLAY:process.env.DISPLAY||':qa-ozone-headless'};delete env.WENDAO_ELECTRON;
const child=cp.spawn('bash',[path.join(root,'开始试玩.sh'),'--ozone-platform=headless','--disable-gpu','--remote-debugging-pipe','--user-data-dir='+tmp],{cwd:os.tmpdir(),env,stdio:['ignore','ignore','pipe','pipe','pipe']});let errors='',buf='',sid,seq=0;const pending=new Map();
child.stderr.on('data',b=>{errors=(errors+b.toString()).slice(-11000)});
child.stdio[4].on('data',b=>{buf+=b.toString();for(let ix;(ix=buf.indexOf('\0'))!==-1;){const s=buf.slice(0,ix);buf=buf.slice(ix+1);if(!s)continue;let evt;try{evt=JSON.parse(s)}catch{continue}const w=pending.get(evt.id);if(!w)continue;pending.delete(evt.id);evt.error?w.reject(Error(evt.error.message)):w.resolve(evt.result)}});
child.stdio[3].on('error',()=>{});
function req(method,params={},sessionId){const id=++seq;return new Promise((resolve,reject)=>{const tm=setTimeout(()=>{pending.delete(id);reject(Error('Timeout '+method))},3600);pending.set(id,{resolve:x=>{clearTimeout(tm);resolve(x)},reject:e=>{clearTimeout(tm);reject(e)}});child.stdio[3].write(JSON.stringify({id,method,params,...(sessionId?{sessionId}:{})})+'\0')})}
async function until(fn,label){let v;for(let end=Date.now()+17000;Date.now()<end;){if(child.exitCode!==null)throw Error('Launcher exited: '+child.exitCode);try{v=await fn();if(v)return v}catch(e){v=e.message}await delay(100)}throw Error('No '+label+': '+JSON.stringify(v))}
async function ev(expression){const r=await req('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true},sid);if(r.exceptionDetails)throw Error(r.exceptionDetails.text);return r.result.value}

const mode=process.argv[3]||'guide';const checks=[];
const ok=(x)=>{checks.push(x);console.log('PASS:',x)};
const tag=JSON.stringify;
const action=l=>`[...document.querySelectorAll('button,summary')].find(e=>e.textContent.trim()===${tag(l)})`;
async function click(l){const point=await until(()=>ev(`(()=>{const b=${action(l)};if(!b||b.disabled||!b.getClientRects().length)return null;b.scrollIntoView({block:'center',inline:'nearest',behavior:'instant'});const r=b.getBoundingClientRect(),x=Math.round(r.x+r.width/2),y=Math.round(r.y+r.height/2);return b.contains(document.elementFromPoint(x,y))?{x,y}:null})()`),l+' center hit test');await req('Input.dispatchMouseEvent',{type:'mouseMoved',...point},sid);await req('Input.dispatchMouseEvent',{type:'mousePressed',button:'left',clickCount:1,...point},sid);await req('Input.dispatchMouseEvent',{type:'mouseReleased',button:'left',clickCount:1,...point},sid);}
async function receipt(l){await until(()=>ev(`document.querySelector('.feedback')?.textContent.includes(${tag(l+'已提交')})`),l+' committed');}
async function observe(){await ev("window._trusted=[];document.addEventListener('click',e=>{if(e.isTrusted)window._trusted.push(e.target.closest('button,summary')?.textContent.trim())},true)");}
async function key(name,code){const p={key:name,code:name,windowsVirtualKeyCode:code,nativeVirtualKeyCode:code};await req('Input.dispatchKeyEvent',{...p,type:'rawKeyDown'},sid);if(name==='Enter')await req('Input.dispatchKeyEvent',{...p,type:'char',text:'\r',unmodifiedText:'\r'},sid);await req('Input.dispatchKeyEvent',{...p,type:'keyUp'},sid)}
async function tabActivate(l){for(let i=0;i<190;i++){if(await ev(`document.activeElement===${action(l)}`)){await key('Enter',13);return}await key('Tab',9);}throw Error('Tab could not reach '+l)}
const read=()=>ev('window.world.query().then(r=>r.snapshot)');
const bySel=css=>'document.querySelector('+JSON.stringify(css)+')';
async function pointedElm(expr,method='pointer'){
 if(method==='key'){
  for(let i=0;i<160;i++){if(await ev('document.activeElement===('+expr+')')){await key('Enter',13);return}await key('Tab',9)}
  throw Error('keyboard unreachable '+expr);
 }
 const pt=await until(()=>ev(`(()=>{const b=${expr};if(!b||b.disabled||!b.getClientRects().length)return null;b.scrollIntoView({block:'center',inline:'center',behavior:'instant'});const r=b.getBoundingClientRect(),x=Math.floor(r.x+r.width/2),y=Math.floor(r.y+r.height/2);const hit=document.elementFromPoint(x,y);return hit&&(b===hit||b.contains(hit))?{x,y}:null})()`),'real hit: '+expr);
 for(const [type,button,clickCount] of [['mouseMoved','none',0],['mousePressed','left',1],['mouseReleased','left',1]])await req('Input.dispatchMouseEvent',{type,button,clickCount,...pt},sid);
}
const sel=(s,m)=>pointedElm(bySel(s),m);
async function applied(select,predicate,label,method){await sel(select,method);return await until(async()=>{let s=await read();return predicate(s)?s:null},label)}
let evidence={positions:[],verification:[]};async function assertText(sel,fragment){assert((await ev('document.querySelector('+tag(sel)+')?.textContent||""')).includes(fragment),sel+' must display '+fragment)}
(async()=>{
 const page=await until(async()=>(await req('Target.getTargets')).targetInfos.find(x=>x.type==='page'&&x.url.startsWith('file:')&&x.url.endsWith('dist/index.html')),'extracted file renderer');assert.equal(fs.realpathSync('/proc/'+child.pid+'/exe'),fs.realpathSync(path.join(root,'runtime/linux-x64/electron')));
 sid=(await req('Target.attachToTarget',{targetId:page.targetId,flatten:true})).sessionId;await req('Page.enable',{},sid);await req('Page.bringToFront',{},sid);await until(()=>ev("document.querySelector('.feedback')?.textContent.includes('已同步')"),'live engine');await observe();

 await click('新建旅程');await receipt('新建旅程');
 const opening=await read();
 if(mode==='give') {await click('采药');await receipt('采药');}
 const beforeNav=await read();await sel('[data-page=tales]');await until(()=>ev("!!document.querySelector('[data-command=TaleSeek]')"),'闻踪 panel');
 const afterNav=await read();assert.equal(afterNav.hash,beforeNav.hash);ok('opening 闻踪 does not mutate the world');
 const opened=await applied('[data-command=TaleSeek]',s=>s.tick>beforeNav.tick && s.tales.active,'trusted detail opening','key');
 const id=opened.tales.active.id;assert(id>0);assert((await ev('document.body.innerText')).includes(opened.tales.active.witnessName));ok('keyboard seek produced real NPC '+opened.tales.active.witnessName+' at tick '+opened.tick);
 const cmd=mode==='give'?'TaleGive':'TaleGuide';const label=mode==='give'?'赠药相助':'引路采药';assert(opened.tales.enabled[mode],JSON.stringify(opened.tales));
 const done=await applied('[data-command='+cmd+']',s=>s.tick>opened.tick && (!s.tales.active||s.tales.active.id!==id),'resolution changes authority');
 if(mode==='give')assert.equal(done.player.herbs,opened.player.herbs-1);
 ok(label+' resolved case '+id+'; tick '+opened.tick+'→'+done.tick);
 const queryOnly=await read();assert.equal(queryOnly.hash,done.hash);evidence.trusted=await ev("window._trusted.filter(Boolean)");assert(evidence.trusted.includes(label)&&evidence.trusted.includes('打听乡闻'));evidence.history=done.tales.history.slice(-4);
 const details=await ev("Array.from(document.querySelectorAll('details')).filter(e=>e.querySelector('summary')?.innerText.includes('追溯来由')).length");assert(details>0,'no local causal drill-down');await pointedElm("[...document.querySelectorAll('.taleRegister details summary')][0]");await until(()=>ev("!!document.querySelector('.taleRegister details[open]')"),'causal expansion');evidence.visibleCause=await ev("document.querySelector('.taleRegister details[open]').innerText");ok('real coordinate click opens the direct cause in the notebook');
 const feedback=await ev("document.querySelector('.feedback')?.textContent");evidence.feedback=feedback;
 await req('Page.reload',{},sid);await until(()=>ev("document.querySelector('.feedback')?.textContent.includes('已同步')"),'renderer renew');assert.equal((await read()).hash,done.hash);ok('renderer reload preserves resolved encounter');
 console.log('QA08_UI_OK',JSON.stringify({mode,checks,evidence}));await req('Browser.close').catch(()=>{});if(child.exitCode===null)await Promise.race([new Promise(r=>child.once('close',r)),delay(800)]);
})().catch(async e=>{try{console.error('on failure visible:',await ev("JSON.stringify({feedback:document.querySelector('.feedback')?.innerText,focus:document.activeElement?.innerText?.slice(0,60),actions:[...document.querySelectorAll('[data-command]')].map(x=>[x.dataset.command,x.disabled,x.textContent.trim()]),recent:window._trusted?.slice(-10)})"))}catch{}console.error('QA08_UI_FAIL',e.stack,errors.slice(-2400));process.exitCode=1}).finally(()=>{if(child.exitCode===null)child.kill('SIGTERM');setTimeout(()=>process.exit(process.exitCode||0),300)});
