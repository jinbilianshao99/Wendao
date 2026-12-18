'use strict';
// Synthetic renderer contracts; real Linux coordinate/keyboard tests use the complete packaged worker.
const {test}=require('node:test'),assert=require('node:assert/strict'),{JSDOM,VirtualConsole}=require('jsdom'),fs=require('node:fs'),path=require('node:path'),{checkedAction}=require('../desktop/protocol.cjs');
const root=path.join(__dirname,'..');
async function until(f){const deadline=Date.now()+5000;while(Date.now()<deadline){if(f())return;await new Promise(r=>setTimeout(r,12))}assert.fail('UI never reached expected state')}
function setup(){
 const d=new JSDOM(fs.readFileSync(path.join(root,'src/index.html'),'utf8'),{runScripts:'outside-only',url:'file:///app/index.html',pretendToBeVisual:true,virtualConsole:new VirtualConsole()}),w=d.window,doc=w.document;
 const evt=(id,parent,text)=>({id,parent,tick:id+10,text});
 const snap={tick:13,revision:7,seed:101,paused:true,player:{id:1,name:'游人',region:1},regions:[{id:1,name:'白露',neighbors:[],known:true}],events:[],npcs:[],
 chronicle:[evt(3,99,'背篓见底'),evt(4,3,'山客来问'),evt(5,4,'借药相助'),evt(6,0,'另有一事')],
 tales:{region:1,active:null,reasons:{seek:'',give:'行囊无草',guide:''},enabled:{seek:true,give:false,guide:true},history:[evt(7,77,'留下一条传闻')]}};
 const calls=[];let refuse=false;
 Object.assign(w,{TextEncoder,TextDecoder,structuredClone});w.world={onStatus:()=>()=>{},query:async()=>({snapshot:structuredClone(snap),inJourney:true,recovering:false}),act:async(a,p,t,r)=>{
 calls.push(JSON.parse(JSON.stringify([a,p,t,r])));if(refuse)return {status:'rejected',reason:'STALE_TICK'};if(a==='TaleSeek')snap.tales.active={id:49,title:'山中相逢',detail:'路旁有人问草',opened:13,deadline:40,witness:2,witnessName:'山客'};if(a==='TaleGuide')snap.tales.active=null;snap.tick++;snap.revision++;
 return {status:'committed',snapshot:structuredClone(snap)};}};
 w.eval(fs.readFileSync(path.join(root,'dist/index.js'),'utf8'));return {doc,calls,refuse:()=>refuse=true,close:()=>d.window.close()};
}
test('闻踪: navigation never sends commands; seek and guide use actual case IDs, disable with reason, handle stale without changing state',async()=>{
 const {doc,calls,refuse,close}=setup(),get=s=>doc.querySelector(s);try{
 await until(()=>get('[data-page=tales]'));get('[data-page=tales]').click();await until(()=>get('[data-command=TaleSeek]'));assert.equal(calls.length,0);
 const seek=get('[data-command=TaleSeek]');seek.focus();assert.equal(doc.activeElement,seek);seek.click();await until(()=>get('[data-command=TaleGuide]'));assert.deepEqual(calls[0],['TaleSeek',{},13,7]);const give=get('[data-command=TaleGive]');assert(give.disabled);assert.match(doc.getElementById(give.getAttribute('aria-describedby')).textContent,/行囊无草/);
 assert.match(get('.taleCurrent').textContent,/山客/);refuse();get('[data-command=TaleGuide]').click();await until(()=>get('[data-testid=action-receipt]')?.textContent.includes('世界已经变化'));assert.deepEqual(calls[1],['TaleGuide',{id:49},14,8]);assert(get('[data-command=TaleGuide]'));assert.match(get('.taleRegister').textContent,/不在当前可见乡闻/);
 }finally{close()}
});
test('手记: follows only visible ancestor IDs, reports missing link and filters independent entries',async()=>{
 const {doc,calls,close}=setup(),get=s=>doc.querySelector(s);try{await until(()=>get('[data-page=journal]'));get('[data-page=journal]').click();await until(()=>get('.chronicleTools'));
 const item=[...doc.querySelectorAll('.log>li')].find(i=>i.childNodes[2]?.textContent?.includes('借药相助')||i.textContent.startsWith('第 15 时 借药相助'));assert(item);assert.equal(item.querySelectorAll('.causeTrail>li').length,2);assert.match(item.textContent,/前因不在/);
 get('.chronicleTools input[type=checkbox]').click();await until(()=>doc.querySelectorAll('.log>li').length===3);assert(!get('.log').textContent.includes('另有一事'));assert.equal(calls.length,0);
 }finally{close()}
});
test('Tale commands accept positive safe case IDs only; cannot submit rewards or witnesses',()=>{
 for(const a of ['TaleGive','TaleGuide']){assert.equal(checkedAction(a,{id:42},7).payload.id,42);for(const id of [undefined,0,-1,2.5,'42',Infinity,Number.MAX_SAFE_INTEGER+1])assert.throws(()=>checkedAction(a,{id},7));assert.throws(()=>checkedAction(a,{id:2,witness:4},7));}
 assert.doesNotThrow(()=>checkedAction('TaleSeek',{},0));assert.throws(()=>checkedAction('TaleSeek',{reward:4},0));
});
