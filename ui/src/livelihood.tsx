import React,{useId} from 'react';
import {Sigil} from './artwork';
import {type Snapshot,type Action,type Payload,show} from './types';

type Run=(a:Action,p?:Payload)=>void;
type Access={s:Snapshot;may:boolean;blocked:string;run:Run;atlas:()=>void};
type Control={name:Action;label:string;condition:boolean;reason:string;detail?:string;data?:Payload;warn?:string};
const names={sand:'灵砂',sieve:'灵筛'};
function Button({c,run,blocked}:{c:Control;run:Run;blocked:string}){
 const id=useId(),reason=blocked||(!c.condition?(c.reason||'当前条件不足，请查看下方账册。'):'');
 const btn=<button type="button" data-command={c.name} data-to={c.data?.to} aria-describedby={id} disabled={!!reason} onClick={()=>run(c.name,c.data||{})}>{c.label}</button>;
 return <div className="ledgerChoice">{c.warn&&!reason?<details><summary>{c.warn}</summary>{btn}</details>:btn}<small id={id}>{reason||c.detail}</small></div>;
}
function known(s:Snapshot,id:number){const r=s.regions.find(r=>r.id===id);return r&&r.known!==false&&r.name?r.name:'第 '+id+' 境';}
// Keep route-finding inside observed terrain; never exploit adjacency beyond the fog of war.
function nextLeg(s:Snapshot,goal:number):number|undefined{
 const start=s.player.region,seen=new Set([start]),queue=[{id:start,first:start}];
 for(let i=0;i<queue.length;i++){const p=queue[i],r=s.regions.find(r=>r.id===p.id);
  if(!r||(p.id!==start&&r.known!==true))continue;
  for(const n of r.neighbors){if(seen.has(n))continue;seen.add(n);const first=p.id===start?n:p.first;if(n===goal)return first;queue.push({id:n,first});}
 }return undefined;
}
function Way({s,goal,may,run,atlas,blocked}:{s:Snapshot;goal:number}&Omit<Access,'s'>){
 if(s.player.region===goal)return null;const leg=nextLeg(s,goal);
 return <div className="wayLine"><Sigil kind="freight"/><div><b>去往{known(s,goal)}</b><small>{leg===undefined?'舆图上尚无连通的已知路线。先踏勘邻地。':leg===goal?'目标就在邻境。走完这一程，再决定下一步。':'途中需经'+known(s,leg)+'。只走一段，不会自动代你交差。'}</small></div>{leg!==undefined?<button data-travel-to={leg} disabled={!may} title={blocked||undefined} onClick={()=>run('Move',{to:leg})}>{leg===goal?'出发去'+known(s,goal):'先去'+known(s,leg)}</button>:<button onClick={atlas}>展开舆图</button>}</div>;
}
function Head({kind,num,en,title,desc}:{kind:string;num:string;en:string;title:string;desc:string}){
 return <div className={'ledgerHead '+kind}><div><p className="eyebrow">{num} · {en}</p><h2>{title}</h2><p>{desc}</p></div><div className="ledgerStamp" aria-hidden="true"><Sigil kind={kind}/></div></div>;
}
function Count({label,v,unit=''}:{label:string;v:unknown;unit?:string}){return <span><small>{label}</small><b>{show(v)}</b>{unit&&<em>{unit}</em>}</span>;}
export function FreightDesk(p:Access){
 const {s,run,blocked}=p,f=s.freight;
 if(!f)return <p role="status">当前引擎没有提供驿路账本。请使用同一版本的界面与引擎。</p>;
 const e=f.enabled,reason=(k:keyof typeof e,alt:string)=>f.reasons?.[k]||alt,cmd=(c:Control)=><Button c={c} run={run} blocked={blocked}/>,load=f.active;
 return <div className="ledger freightDesk">
 <Head kind="freight" num="陆" en="驿路 / WAYBILL" title="山行驿站" desc="货有来处，路有归人。替两地运一批实货，或自己炼器采药；两条路都不必入社。"/>
 <div className="ledgerCounts"><Count label="脚下" v={known(s,s.player.region)}/><Count label="随身灵钱" v={s.market?.coins}/><Count label="运抵" v={f.delivered} unit="单"/><Count label="累计运费收入" v={f.fees}/></div>
 {load?<section className="docket" key={load.from+'-'+load.to+'-'+load.deadline}><span className="miniSeal">在途</span><h3>随身运单 · {load.label||names[load.item]}</h3><p>{known(s,load.from)} → <b>{known(s,load.to)}</b> · 数量 {load.quantity} · 交货领 {load.fee} 灵钱</p><p>截止第 {load.deadline} 时 · 还剩 {Math.max(0,load.deadline-s.tick)} 时。未交或退运不领运费。</p>
 <Way {...p} goal={load.to}/><div className="ledgerActions">{cmd({name:'FreightDeliver',label:'交付货物',condition:e.deliver,reason:reason('deliver','抵达运单的目的地才能交付。'),detail:'耗 1 时，运费归你。'})}
 {cmd({name:'FreightCancel',label:'确认退运',warn:'退还这批货物…',condition:e.cancel,reason:reason('cancel','当前无法退运。'),detail:'耗 1 时，退还托管货物与款项，没有报酬。'})}</div></section>
 :<section className="docket"><span className="miniSeal">挂牌</span><h3>本地货单</h3>{f.offers.length?f.offers.map(o=><article className="freightOffer" key={o.to}><div><b>{o.label||names[o.item]} × {o.quantity}</b><p>{known(s,s.player.region)} → {known(s,o.to)} · 预估行程 {o.hours} 时</p><small>货款 {o.price}（柜台托管，不用垫付） · 你的运费 {o.fee} 灵钱</small></div>{cmd({name:'FreightAccept',data:{to:o.to},label:'接下运单',condition:e.accept,reason:reason('accept','无法接单。'),detail:'接货耗 1 时；七日内运抵。'})}</article>):<><p className="quietLine">{reason('accept','此刻柜上没有可接的货单。')}</p>{!f.station&&<Way {...p} goal={f.home}/>}</>}</section>}
 <section className="craftBench"><p className="eyebrow">手艺 / FIELDCRAFT</p><h3>山野器作</h3><p>晨露草可以卖，也能炼成可用三次的采药灵筛。凝砂和筛药都要消耗当地资源；若此地告罄，可以换一境，或过一日再看。</p><div className="ledgerCounts compact"><Count label="随身灵砂" v={f.sand}/><Count label="随身药草" v={s.player.herbs}/><Count label="灵筛余力" v={f.charges} unit="/ 3"/></div>
 <div className="workSteps">{([
 ['CondenseSand','凝取灵砂','condense','1 点当地灵气 · 2 时 → 1 份砂'],
 ['ForgeSieve','炼制灵筛','forge','2 砂 + 1 草 · 3 时 → 1 把三次灵筛'],
 ['SiftHerbs','用筛采药','sift','1 次余力 + 当地 2 株药材 · 1 时 → 2 草']
 ] as const).map(([name,label,k,detail],i)=><div className="benchStep" key={name}><span aria-hidden="true">0{i+1}</span><p>{detail}</p>{cmd({name,label,condition:e[k],reason:reason(k,detail),detail:'条件已齐，可操作。'})}</div>)}</div></section>
 {f.last&&<p className="ledgerNote"><b>驿中近闻</b>　{f.last}</p>}
 <details className="marginal"><summary>翻看驿行账簿</summary><p>已运抵 {f.delivered} 单 · 已退或逾期 {f.cancelled} 单 · 运费收入 {f.fees} 灵钱</p><p>驿路记载：乡人运抵 {f.npcDelivered} · 产砂 {f.produced} · 制器 {f.crafted} · 耗用 {f.used} · 短缺 {f.shortage}。</p></details></div>;
}
export function GuildHall(p:Access){
 const {s,run,blocked}=p,g=s.guild;if(!g)return <p role="status">当前引擎没有提供药社名册。请使用同一版本的界面与引擎。</p>;
 const e=g.enabled,cmd=(name:Action,k:keyof typeof e,label:string,detail:string,warn?:string)=><Button run={run} blocked={blocked} c={{name,label,condition:e[k],reason:g.reasons[k],detail,warn}}/>;
 return <div className="ledger guildHall"><Head kind="guild" num="柒" en="药社 / FELLOWSHIP" title={g.name} desc="白露的行医人共用一柜药草。你可以做散修，也能自愿入社，把多余的一株留给需要的人。"/>
 <div className="ledgerCounts"><Count label="你的身份" v={g.member?'在册社员':'社外行者'}/><Count label="你曾捐草" v={g.playerDonated} unit="株"/><Count label="你曾领草" v={g.playerClaimed} unit="株"/></div>
 <section className="docket"><span className="miniSeal">{g.here?'在场':'远闻'}</span><h3>{g.here?'白露药柜':'白露社址'}</h3>{g.here?<p>社库 <strong>{g.stock} / {g.capacity}</strong> 株 · 随身草药 <strong>{show(s.player.herbs)}</strong> 株。只有空囊才可领一株，两次领取至少相隔七日。</p>:<p>离开社址后看不到柜存、成员和值守近况。想入社、捐草或领取，先走到白露。</p>}
 {!g.here&&<Way {...p} goal={g.region}/>}
 <div className="ledgerActions">{!g.member?cmd('GuildJoin','join','登记入社','耗 1 时，无需交钱。'):<>{cmd('GuildAid','aid','捐出一株药草','耗 1 时，你的药草移入社库。')}{cmd('GuildClaim','claim','领取一株药草','耗 1 时，一株社库药草入你的行囊。')}{cmd('GuildLeave','leave','确认退社','耗 1 时；退社后仍可自由修行。','离开药社…')}</>}</div>
 {g.member&&s.tick<g.nextClaimTick&&<small>下次可领最早是第 {g.nextClaimTick} 时；退社重入不重置间隔。</small>}</section>
 {g.here&&<><p className="ledgerNote"><b>社中近闻</b>　{g.lastEvent||'暂无新事。'}</p><details className="marginal"><summary>展开在地社簿 · {g.members.length} 名在册人物</summary><p>累计捐草 {g.donated} 株 · 累计领草 {g.claimed} 株。</p>{g.members.length?<ul className="guildRoll">{g.members.map(n=><li key={n.id}><b>{n.name}{g.steward===n.id?' · 值守':''}</b><span>捐 {n.contributed} / 领 {n.claimed}</span></li>)}</ul>:<p>本册暂无人物记录。</p>}</details></>}</div>;
}
