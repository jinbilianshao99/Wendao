'use strict';
const {test}=require('node:test'),assert=require('node:assert/strict'),fs=require('node:fs'),os=require('node:os'),path=require('node:path');
const {trustedEntry}=require('../desktop/document.cjs'),{WorkerLink}=require('../desktop/worker.cjs');
test('trust only the exact local document; permit anchors and safely encode special paths',()=>{
 const input=path.resolve('中文 空间 [%20] # ?','ui','dist','index.html'),{url,accepts}=trustedEntry(input);
 assert.equal(accepts(url),true);assert.equal(accepts(url+'#content'),true);
 assert.equal(accepts(url+'?other=1'),false);assert.equal(accepts(url+'.bak'),false);
 assert.equal(accepts(url.replace('index.html','%2Findex.html')),false);
 assert.equal(accepts('https://example.invalid/index.html'),false);assert.equal(accepts('not-a-url'),false);
});
const bin=process.env.WENDAO_TEST_WORKER||path.join(__dirname,'../bin',process.platform==='win32'?'sim-worker.exe':'sim-worker');
test('query reflects worker-session lifecycle; reject/reload do not discard or invent progress',{skip:!fs.existsSync(bin)},async t=>{
 const dir=fs.mkdtempSync(path.join(os.tmpdir(),'wendao-session-state-')),link=new WorkerLink(path.resolve(bin),dir);
 t.after(()=>{link.close();fs.rmSync(dir,{recursive:true,force:true});});
 const state=q=>[q.inJourney,q.dirty,q.recovering];
 let q=await link.query();assert.deepEqual(state(q),[false,false,false]);
 const act=(a,p)=>link.act(a,p,q.snapshot.tick,q.snapshot.revision);
 assert.equal((await act('Load',{slotId:'missing'})).status,'rejected');assert.deepEqual(state(q=await link.query()),[false,false,false]);
 assert.equal((await act('NewGame',{seed:101,name:'试玩'})).status,'committed');assert.deepEqual(state(q=await link.query()),[true,false,false]);
 assert.equal((await act('Gather',{})).status,'committed');assert.deepEqual(state(q=await link.query()),[true,true,false]);
 assert.equal((await act('Save',{slotId:'test_1'})).status,'committed');assert.deepEqual(state(q=await link.query()),[true,false,false]);
 assert.equal((await act('Advance',{hours:1})).status,'committed');assert.deepEqual(state(q=await link.query()),[true,true,false]);
 const incident=new Promise(resolve=>{link.notice=resolve});link.child.kill();assert.equal((await incident).reason,'WORKER_DISCONNECTED');assert.deepEqual(state(q=await link.query()),[false,false,true]);await assert.rejects(act('Gather',{}),/RESTORE_REQUIRED/);
 assert.equal((await act('Load',{slotId:'test_1'})).status,'committed');assert.deepEqual(state(q=await link.query()),[true,false,false]);
});
test('absent worker gives an actionable startup reason, not an unhandled event',async t=>{
 const dir=fs.mkdtempSync(path.join(os.tmpdir(),'wendao-missing-')),link=new WorkerLink(path.join(dir,'missing'),dir);t.after(()=>{link.close();fs.rmSync(dir,{recursive:true,force:true})});await assert.rejects(link.query(),/WORKER_NOT_FOUND/);
});
