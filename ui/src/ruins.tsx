import React,{useId} from 'react';
import type {Action,Payload,RuinKey,Snapshot} from './types';
import {CliffScroll} from './artwork';

type Props={s:Snapshot;blocked:string;run:(a:Action,p?:Payload)=>void;go:(page:'travel'|'journal'|'market')=>void};
export function Ruins({s,blocked,run,go}:Props){
 const view=s.ruins,uid=useId();
 if(!view)return <p role="status">本次快照没有寻境记录。请用同一份试玩包的启动脚本进入。</p>;
 const site=view.site,region=s.regions.find(v=>v.id===s.player.region),place=region?.name||'第 '+s.player.region+' 境';
 const examined=view.surveyed;
 const events=[...view.history].sort((a,b)=>b.tick-a.tick||b.id-a.id);
 function act(command:Action,key:RuinKey,label:string,tip:string){
  const why=blocked||(key!=='survey'&&!site?'尚未发现遗址。':'')||(!view!.enabled[key]?(view!.reasons[key]||'当前无法进行此项行动。'):'');
  return <div className="ledgerChoice"><button type="button" data-command={command} aria-describedby={uid+key} disabled={!!why} onClick={()=>{if(why)return;if(key==='survey')run(command,{});else if(site)run(command,{id:site.id});}}>{label}</button><small id={uid+key}>{tip}{why?' · '+why:''}</small></div>
 }
 return <div className="ruinBoard"><header className="ruinCover"><CliffScroll/><div><p className="eyebrow">玖 · 寻境 / FIELD ATLAS</p><h2>山中寻境</h2><p>踏勘 · 参悟 · 采收</p></div></header>
 <div className="ruinLocal"><span>所在　<b>{place}</b></span><span>第 {s.tick} 时</span></div>
 {!examined?<section className="docket ruinSite"><span className="miniSeal">未勘</span><h3>循山势探路</h3><p>花两个时辰查看脚下山野。可能发现遗址，也可能只留下踏勘记录。别处的情况，要亲自走到才知道。</p>{act('RuinSurvey','survey','踏勘此地','2 时 · 仅探查当前区域')}</section>:
 !site?<section className="docket ruinSite"><span className="miniSeal">已勘</span><h3>这里没有发现遗址</h3><p>同一处重查不会换一份结果。去山河看看邻路，或转去做自己的日课。</p></section>:
 <section className="docket ruinSite"><span className="miniSeal">{site.remaining>0?'有所发现':'余痕'}</span><h3>{site.name}</h3>
 <p>遗址余蕴 <b>{site.remaining} / {site.capacity}</b>。{site.remaining>0?'参悟和采收取自同一处机缘，选定一条，另一条就会错过。旁人也可能先到。':'此处已被取用；再来不会重置。'}</p>
 {site.remaining>0?<div className="ruinChoices"><section><p className="eyebrow">壹 · 问道</p><h4>留在石前，静观残纹</h4>{act('RuinStudy','study','参悟残纹','4 时 · 预计增加 '+site.studyGain+' 修为，不越过当前境界门槛')}</section><section><p className="eyebrow">贰 · 入世</p><h4>收下石畔的灵草</h4>{act('RuinHarvest','harvest','采收灵草','2 时 · 预计得到 '+site.harvestGain+' 株药材，可入药市或自用')}</section></div>:<p data-testid="ruin-outcome" className="ruinOutcome">{site.outcome||'此地只余石痕。'}</p>}</section>}
 <div className="taleByway"><span>离开不消耗此地机缘。</span><button type="button" onClick={()=>go('travel')}>回到山河</button></div>
 <details className="ruinNotes" open><summary>寻境札记 <small>{events.length} 则可见</small></summary>{events.length?<ol className="log">{events.slice(0,8).map(e=><li key={e.id}><time>第 {e.tick} 时</time> {e.text}</li>)}</ol>:<p>暂无可见记录。</p>}</details><div className="buttons"><button type="button" onClick={()=>go('journal')}>查阅世界手记</button><button type="button" onClick={()=>go('market')}>去药市</button></div></div>;
}
