/*
 * Start exactly the Chinese shell launcher using bundled Linux Electron and an isolated user data dir.
 * Ozone headless replaces a physical X screen on build machines only. The DevTools test channel is a private
 * inherited FD pair, not a listening port. Does not bypass Electron sandbox or change any packaged file.
 * node pointer-input-qa.cjs /path/to/extracted/release hot (or old for comparison)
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

const mode=process.argv[3]||'hot';const checks=[];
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
 sid=(await req('Target.attachToTarget',{targetId:page.targetId,flatten:true})).sessionId;await req('Page.enable',{},sid);await req('Page.bringToFront',{},sid);await req('Emulation.setDeviceMetricsOverride',{width:mode==='narrow'?720:1440,height:mode==='narrow'?760:1040,deviceScaleFactor:1,mobile:false},sid);await until(()=>ev("document.querySelector('.feedback')?.textContent.includes('已同步')"),'live engine');await observe();


 await click('新建旅程'); await receipt('新建旅程');
 const initial=await read();
 const labelbutton=l=>pointedElm(action(l));
 const pic=async(prefix,s)=>{if(s)await ev("document.querySelector("+tag(s)+")?.scrollIntoView({block:'start',behavior:'instant'})");await delay(200);const p=await req('Page.captureScreenshot',{format:'png'},sid);fs.writeFileSync(path.join(__dirname,'evidence',prefix+'-'+mode+'.png'),Buffer.from(p.data,'base64'))};
 const width=()=>ev('({page:document.documentElement.scrollWidth,screen:innerWidth})');
 await sel('[data-page=world]');assert((await ev("document.body.innerText")).includes('沉璧川'));ok('world gazetteer with original setting');await pic('沉璧川志','.gazette');
 await sel('[data-page=travel]');await until(()=>ev("document.querySelector('[data-map-to]')!==null"),'new atlas');
 const candidate=initial.player.region;assert.equal(candidate,1);const n=initial.regions.find(r=>r.id===candidate).neighbors[0];
 await pic('山河旅行图','.fieldAtlas');const w=await width();assert(w.page<=w.screen+1,'horizontal overflow '+JSON.stringify(w));ok('visible SVG world atlas viewport '+JSON.stringify(w));

 const view=()=>ev("document.querySelector('[data-atlas-viewport]').getAttribute('viewBox')");let v0=await view();await sel('[data-map-tool=zoom-in]');let v1=await view();assert.notEqual(v0,v1,'zoom control did not move viewBox');
 await ev("document.querySelector('[data-atlas-viewport]').focus()");await key('ArrowRight',39);let v2=await view();if(v1===v2){await key('ArrowLeft',37);v2=await view()}assert.notEqual(v1,v2,'arrows did not pan map');
 await sel('[data-map-tool=overview]');await sel('[data-map-seat="6"]');await until(()=>ev("document.querySelector('.atlasSeatNote')?.textContent.includes('听炉院')"),'public seat');await sel('.atlasSeatNote button');ok('real map zoom, keyboard pan and overview');
 

 const numRegs=()=>ev("document.querySelectorAll('[data-map-register]').length");if(await numRegs()===0)await sel('[data-map-tool=register]');assert.equal(await numRegs(),32,'public gazetteer incomplete');await pic('山河旅行图','.fieldAtlas');const remote=await ev("Array.from(document.querySelectorAll('[data-map-register]')).map(x=>+x.dataset.mapRegister).find(i=>i!==1&&i!==6&&i!==16&&!document.querySelector('[data-map-to=\"'+i+'\"]'))");assert(remote);
 await sel('[data-map-register="'+remote+'"] .registerHit');await until(()=>ev("!!document.querySelector('.atlasRollNote')"),'remote static geography');const stateAfter=await read();assert.equal(stateAfter.hash,initial.hash);assert.equal(stateAfter.regions.find(r=>r.id===remote).stock,-1);assert.equal(await ev("document.querySelector('.regionDetail button').disabled"),true);
 await sel('[data-map-tool=register]');assert.equal(await numRegs(),0);await sel('[data-map-tool=register]');assert.equal(await numRegs(),32);ok('32 public records toggle without revealing stock or allowing remote travel');
 await sel('[data-page=sects]');await until(()=>ev("!!document.querySelector('[data-command=SectJoin]:not(:disabled)')"),'actual sect panel');
 await pic('宗门行卷','.sectHall');let b=await applied('[data-command=SectJoin]:not(:disabled)',x=>x.revision>initial.revision,'join','key');ok('keyboard joins live organization');
 let c=await applied('[data-command=SectDuty]:not(:disabled)',x=>x.revision>b.revision,'duty');assert.equal(c.sects.schools[0].merit,1);ok('coordinate duty changes engine revision and sect state');const d=await applied('[data-command=SectTrain]:not(:disabled)',x=>x.player.progress>c.player.progress,'training cost');assert.equal(d.sects.schools[0].merit,0);assert.equal(d.player.progress-c.player.progress,12);ok('school lesson consumed merit for 12 cultivation');await click('离开师门…');const f=await applied('[data-command=SectLeave]',x=>x.sects.member===0,'leave confirmation');assert.equal(f.sects.schools[0].trained,1);ok('explicit leave retained training ledger');
 await sel('[data-page=travel]');await sel('[data-map-to="'+n+'"] .hitRing');await click('前往此地');const moved=await until(async()=>{const s=await read();return s.player.region===n&&s},'travel to linked destination '+n);ok('map marker and move: '+n);
 await req('Page.reload',{},sid);await until(()=>ev("document.querySelector('.feedback')?.textContent.includes('已同步')"),'reload');assert.equal((await read()).hash,moved.hash);ok('renderer reload preserved world');
 console.log('QA10_UI_OK',JSON.stringify({mode,checks})); await req('Browser.close').catch(()=>{});if(child.exitCode===null)await Promise.race([new Promise(r=>child.once('close',r)),delay(800)]);
})().catch(async e=>{try{console.error('on failure visible:',await ev("JSON.stringify({feedback:document.querySelector('.feedback')?.innerText,focus:document.activeElement?.innerText?.slice(0,60),actions:[...document.querySelectorAll('[data-command]')].map(x=>[x.dataset.command,x.disabled,x.textContent.trim()]),recent:window._trusted?.slice(-10)})"))}catch{}console.error('QA09_UI_FAIL',e.stack,errors.slice(-2400));process.exitCode=1}).finally(()=>{if(child.exitCode===null)child.kill('SIGTERM');setTimeout(()=>process.exit(process.exitCode||0),300)});
