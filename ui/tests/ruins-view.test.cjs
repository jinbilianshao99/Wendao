'use strict';
const {test}=require('node:test'),assert=require('node:assert/strict'),{JSDOM,VirtualConsole}=require('jsdom'),fs=require('node:fs'),path=require('node:path'),{checkedAction}=require('../desktop/protocol.cjs');
const root=path.join(__dirname,'..');
async function until(f){const end=Date.now()+5000;while(Date.now()<end){if(f())return;await new Promise(r=>setTimeout(r,10))}assert.fail('Unmet UI condition')}
function setup({empty=false}={}){
 const d=new JSDOM(fs.readFileSync(path.join(root,'src/index.html'),'utf8'),{runScripts:'outside-only',url:'file:///demo/index.html',pretendToBeVisual:true,virtualConsole:new VirtualConsole()}),w=d.window,doc=w.document;
 const s={seed:101,tick:6,revision:9,paused:true,regions:[{id:1,name:'鹤鸣山',neighbors:[],known:true}],player:{id:1,name:'访客',region:1,progress:20,threshold:24,herbs:0},npcs:[],events:[],ruins:{region:1,surveyed:false,site:null,enabled:{survey:true,study:false,harvest:false},reasons:{survey:'',study:'',harvest:''},history:[]}};
 const calls=[];Object.assign(w,{TextEncoder,TextDecoder,structuredClone});let refuse=false;
 w.world={query:async()=>({snapshot:structuredClone(s),inJourney:true,recovering:false}),onStatus:()=>()=>{},act:async(a,p,t,r)=>{
 calls.push(JSON.parse(JSON.stringify([a,p,t,r])));if(refuse)return {status:'rejected',reason:'STALE_TICK'};s.tick+=2;s.revision++;
 if(a==='RuinSurvey'){Object.assign(s.ruins,{surveyed:true,site:empty?null:{id:518,name:'山间残纹',capacity:1,remaining:1,studyGain:4,harvestGain:2,outcome:''},enabled:{survey:false,study:false,harvest:true},reasons:{survey:'已勘',study:'此刻无法静坐',harvest:''}})}else if(a==='RuinHarvest'){s.player.herbs+=2;s.ruins.site.remaining=0;s.ruins.site.outcome='你采下两株药';s.ruins.history=[{id:15,parent:0,tick:s.tick,region:1,text:'石畔采得两株药。'}]}
 return {status:'committed',snapshot:structuredClone(s)};}};
 w.eval(fs.readFileSync(path.join(root,'dist/index.js'),'utf8'));return {get:q=>doc.querySelector(q),doc,calls,refuse:b=>{refuse=b},close:()=>d.window.close()};
}
test('寻境只用最近快照报价, 不伪造收益；带事件ID提交、拒绝不改状态、结算后不能再提取',async()=>{
 const {doc,get,calls,refuse,close}=setup(),el=a=>get('[data-command='+a+']');try{
 await until(()=>get('[data-page=ruins]'));get('[data-page=ruins]').click();await until(()=>el('RuinSurvey'));assert.equal(calls.length,0);assert(!el('RuinStudy'));el('RuinSurvey').focus();assert.equal(doc.activeElement,el('RuinSurvey'));
 el('RuinSurvey').click();await until(()=>el('RuinStudy'));assert.deepEqual(calls[0],['RuinSurvey',{},6,9]);assert(el('RuinStudy').disabled);assert.match(doc.getElementById(el('RuinStudy').getAttribute('aria-describedby')).textContent,/4 修为.*此刻无法静坐/);
 refuse(true);el('RuinHarvest').click();await until(()=>get('[data-testid=action-receipt]').textContent.includes('世界已经变化'));assert(el('RuinHarvest'));assert.deepEqual(calls[1],['RuinHarvest',{id:518},8,10]);
 refuse(false);el('RuinHarvest').click();await until(()=>get('[data-testid=ruin-outcome]'));assert(!el('RuinHarvest'));assert.match(get('[data-testid=ruin-outcome]').textContent,/两株/);assert.match(get('.ruinNotes').textContent,/石畔采得/);assert.match(get('[data-testid=action-receipt]').textContent,/药材 0 → 2/);
 }finally{close()}
});
test('寻境踏勘无遗址不展示隐藏选项，不允许本地重刷新掷',async()=>{
 const {get,calls,close}=setup({empty:true});try{await until(()=>get('[data-page=ruins]'));get('[data-page=ruins]').click();await until(()=>get('[data-command=RuinSurvey]'));get('[data-command=RuinSurvey]').click();await until(()=>get('.ruinSite h3').textContent.includes('没有发现'));assert(!get('.ruinSite button'));assert.equal(calls.length,1)}finally{close()}
});
test('寻境白名单仅收受合法遗址 ID，不接受前端指定报酬/地点',()=>{
 for(const a of ['RuinStudy','RuinHarvest']){assert.doesNotThrow(()=>checkedAction(a,{id:781},4));for(const id of [0,-1,1.2,'1',Number.MAX_SAFE_INTEGER+1])assert.throws(()=>checkedAction(a,{id},0));assert.throws(()=>checkedAction(a,{id:1,award:1000},0));}
 assert.doesNotThrow(()=>checkedAction('RuinSurvey',{},4));assert.throws(()=>checkedAction('RuinSurvey',{region:5},4));
});
