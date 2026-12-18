/*
 * Start exactly the Chinese shell launcher using bundled Linux Electron and an isolated user data dir.
 * Ozone headless replaces a physical X screen on build machines only. The DevTools test channel is a private
 * inherited FD pair, not a listening port. Does not bypass Electron sandbox or change any packaged file.
 * node launcher_gate.cjs /path/to/extracted/release optional-output.json
 */
'use strict';
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),cp=require('node:child_process'),assert=require('node:assert/strict');
const root=path.resolve(process.argv[2]),tmp=fs.mkdtempSync(path.join(os.tmpdir(),'wendao-real-launch-')),delay=t=>new Promise(r=>setTimeout(r,t));const env={...process.env,DISPLAY:process.env.DISPLAY||':qa-ozone-headless'};delete env.WENDAO_ELECTRON;
const child=cp.spawn('bash',[path.join(root,'开始试玩.sh'),'--ozone-platform=headless','--disable-gpu','--remote-debugging-pipe','--user-data-dir='+tmp],{cwd:os.tmpdir(),env,stdio:['ignore','ignore','pipe','pipe','pipe']});let errors='',buf='',sid,seq=0;const pending=new Map();
child.stderr.on('data',b=>{errors=(errors+b.toString()).slice(-11000)});
child.stdio[4].on('data',b=>{buf+=b.toString();for(let ix;(ix=buf.indexOf('\0'))!==-1;){const s=buf.slice(0,ix);buf=buf.slice(ix+1);if(!s)continue;let evt;try{evt=JSON.parse(s)}catch{continue}const w=pending.get(evt.id);if(!w)continue;pending.delete(evt.id);evt.error?w.reject(Error(evt.error.message)):w.resolve(evt.result)}});
child.stdio[3].on('error',()=>{});
function req(method,params={},sessionId){const id=++seq;return new Promise((resolve,reject)=>{const tm=setTimeout(()=>{pending.delete(id);reject(Error('Timeout '+method))},3600);pending.set(id,{resolve:x=>{clearTimeout(tm);resolve(x)},reject:e=>{clearTimeout(tm);reject(e)}});child.stdio[3].write(JSON.stringify({id,method,params,...(sessionId?{sessionId}:{})})+'\0')})}
async function until(fn,label){let v;for(let end=Date.now()+17000;Date.now()<end;){if(child.exitCode!==null)throw Error('Launcher exited: '+child.exitCode);try{v=await fn();if(v)return v}catch(e){v=e.message}await delay(100)}throw Error('No '+label+': '+JSON.stringify(v))}
async function ev(expression){const r=await req('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true},sid);if(r.exceptionDetails)throw Error(r.exceptionDetails.text);return r.result.value}
(async()=>{const page=await until(async()=>(await req('Target.getTargets')).targetInfos.find(x=>x.type==='page'&&x.url.startsWith('file:')&&x.url.endsWith('dist/index.html')),'release renderer');const exe=fs.realpathSync('/proc/'+child.pid+'/exe');assert.equal(exe,fs.realpathSync(path.join(root,'runtime/linux-x64/electron')),'launcher did not select bundled Electron');sid=(await req('Target.attachToTarget',{targetId:page.targetId,flatten:true})).sessionId;await until(()=>ev("document.querySelector('h1')?.textContent.includes('问道苍生')"),'Chinese landing page');
 await until(()=>ev("(()=>{const b=[...document.querySelectorAll('button')].find(x=>x.textContent.trim()==='新建旅程'&&!x.disabled&&x.getClientRects().length);if(!b)return false;b.click();return true;})()"),'interactive New Game');
 const s=await until(()=>ev("window.world.query().then(r=>{const s=r.snapshot;return s?.market&&s?.combat&&s?.favor&&s?.paths?.length===3?{name:s.player.name,seed:s.seed,tick:s.tick,nav:Array.from(document.querySelectorAll('nav button')).map(b=>b.textContent)}:null})"),'live worker');
 const out={result:'PASS',entry:'bash 开始试玩.sh',runtime:'extracted runtime/linux-x64/electron',display:'Ozone headless, no physical screen',sandbox_not_disabled:true,network_listener:false,start:s};
 if(process.argv[3])fs.writeFileSync(process.argv[3],JSON.stringify(out,null,2)+'\n');console.log('LAUNCHER_GATE_PASS',JSON.stringify(out));await req('Browser.close').catch(()=>{});
})().catch(e=>{console.error('LAUNCHER_GATE_FAIL',e.message,errors.slice(-1200));process.exitCode=1}).finally(async()=>{if(child.exitCode===null){child.kill('SIGTERM');await Promise.race([new Promise(r=>child.once('close',r)),delay(800)]);if(child.exitCode===null)child.kill('SIGKILL')}try{fs.rmSync(tmp,{recursive:true,force:true})}catch{}});
