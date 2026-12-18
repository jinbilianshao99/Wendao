import React,{useId} from 'react';
import {Sigil} from './artwork';
import type {Action,Payload,Snapshot} from './types';

type Props={s:Snapshot;blocked:string;run:(a:Action,p?:Payload)=>void;go:(p:'travel'|'journal')=>void};
export function Tales({s,blocked,run,go}:Props){
 const t=s.tales,group=useId();
 if(!t)return <p role="status">当前世界引擎未提供乡闻记录。请从同一份完整的试玩包启动。</p>;
 const a=t.active;
 function choice(k:'seek'|'give'|'guide',name:Action,label:string,cost:string){
  const reason=blocked||(!t!.enabled[k]?(t!.reasons[k]||'目前不满足条件。'):'');
  return <div className="ledgerChoice"><button type="button" data-command={name} aria-describedby={group+k} disabled={!!reason} onClick={()=>run(name,k==='seek'?{}:a?{id:a.id}:{})}>{label}</button><small id={group+k}>{cost}{reason?' · '+reason:''}</small></div>;
 }
 return <div className="taleBoard"><div className="ledgerHead"><div><p className="eyebrow">捌 · 乡闻 / FIELD NOTES</p><h2>山野闻踪</h2><p>问问当地人，有时一句话就能牵出一段际遇。出不出手由你，旁人也会作自己的选择。</p></div><div className="ledgerStamp" aria-hidden="true"><Sigil kind="tales"/></div></div>
 {a?<section className="docket taleCurrent" aria-label="眼前的际遇"><span className="miniSeal">眼前之事</span><h3>{a.title}</h3><p>{a.detail}</p><p className="taleWitness">在地见证：{a.witnessName} · 第 {a.opened} 时起 · 截至第 {a.deadline} 时</p>
 <div className="ledgerActions">{choice('give','TaleGive','赠药相助','1 时 · 赠自己的一株药')}{choice('guide','TaleGuide','引路采药','3 时 · 就地寻草')}</div></section>:
 <section className="docket taleCurrent"><span className="miniSeal">访闻</span><h3>问一声此地近况</h3><p>先打听，再决定是否帮忙。乡闻随人事变化，不保证每次都有新发现。</p><div className="ledgerActions">{choice('seek','TaleSeek','打听乡闻','1 时 · 向当地人询问')}</div></section>}
 <div className="taleByway"><span>不必接下任何事。</span><button type="button" onClick={()=>go('travel')}>回到山河</button></div>
 <section className="taleRegister"><p className="eyebrow">所闻与回应</p><h3>乡闻簿</h3>
 {t.history.length?<ol className="log" aria-label="已知乡闻">{[...t.history].sort((x,y)=>y.tick-x.tick||y.id-x.id).slice(0,24).map(e=>{const parent=e.parent?t.history.find(p=>p.id===e.parent):undefined;
 return <li key={e.id}><time>第 {e.tick} 时</time> {e.text}{e.parent!==0&&<details><summary>追溯来由</summary>{parent?'第 '+parent.tick+' 时 · '+parent.text:'直接前因不在当前可见乡闻中。'}</details>}</li>})}</ol>:<p>你尚未记下此地的乡闻。</p>}
 <button type="button" onClick={()=>go('journal')}>翻开世界手记</button></section></div>
}
