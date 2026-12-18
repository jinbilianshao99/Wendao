import React,{useMemo,useState} from 'react';
import type {Snapshot} from './types';

type Entry=NonNullable<Snapshot['chronicle']>[number];
// The worker has already applied the observer's visibility. Never fill gaps using other feeds.
function trace(entry:Entry,byId:Map<number,Entry>){
 const before:Entry[]=[],seen=new Set([entry.id]);let cur=entry;
 while(cur.parent){const p=byId.get(cur.parent);if(!p||seen.has(p.id))return {before:before.reverse(),gap:true};
  seen.add(p.id);before.push(p);cur=p;
 }
 return {before:before.reverse(),gap:false};
}
export function Chronicle({s,last}:{s:Snapshot;last:string}){
 const [linked,setLinked]=useState(false),[q,setQ]=useState(''),[limit,setLimit]=useState(12);
 const {entries,byId,after}=useMemo(()=>{const entries=[...(s.chronicle||[])].reverse(),byId=new Map(entries.map(n=>[n.id,n])),after=new Map<number,Entry[]>();
  for(const e of entries){if(e.parent&&byId.has(e.parent))after.set(e.parent,[...(after.get(e.parent)||[]),e]);}return {entries,byId,after};
 },[s.chronicle]);
 const rows=entries.filter(e=>(!linked||byId.has(e.parent)||after.has(e.id))&&e.text.includes(q.trim()));
 return <><p className="eyebrow">伍 · 手记 / CHRONICLE</p><h2>可见事件</h2><p>沿一件事往前看它的来由，往后看已经发生的回应。卷外未见之事不作推断。</p>
 <div className="receipt">{last}</div>
 {entries.length?<><div className="chronicleTools"><label>按记载文字查找 <input type="search" value={q} onChange={e=>{setQ(e.target.value);setLimit(12)}}/></label>
 <label><input type="checkbox" checked={linked} onChange={e=>{setLinked(e.target.checked);setLimit(12)}}/> 只看有可见因果的记载</label>
 <small>符合 {rows.length} 条</small></div><ol className="log">{rows.slice(0,limit).map(e=>{const {before,gap}=trace(e,byId),children=after.get(e.id)||[];return <li key={e.id}><time>第 {e.tick} 时</time> {e.text}<details><summary>为何如此？</summary>
 {gap&&<small>更早的直接前因不在本卷可见范围。</small>}{!before.length&&!gap&&<small>未记有可追溯的前因。</small>}
 {before.length>0&&<ol className="causeTrail" aria-label="可见前因">{before.map(b=><li key={b.id}><time>第 {b.tick} 时</time> {b.text}</li>)}</ol>}
 {children.length>0&&<><b className="afterLabel">由此引出的记载</b><ul aria-label="直接后续">{children.map(b=><li key={b.id}><time>第 {b.tick} 时</time> {b.text}</li>)}</ul></>}
 </details></li>})}</ol>{!rows.length&&<p>本卷没有符合条件的记载。</p>}{rows.length>limit&&<button onClick={()=>setLimit(n=>n+12)}>再翻十二条</button>}</>:s.events.length?<ol className="log">{[...s.events].reverse().map((e,i)=><li key={i}>{e}</li>)}</ol>:<p>尚无可见事件。</p>}</>
}
