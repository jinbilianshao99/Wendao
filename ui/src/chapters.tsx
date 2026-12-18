import React from 'react';
import {show,type Snapshot,type Action,type Payload} from './types';
import {Sigil} from './artwork';
export type Page='sects'|'world'|'ruins'|'tales'|'travel'|'person'|'market'|'combat'|'journal'|'freight'|'guild';
export type GuideID='pilgrim'|'herbalist'|'duelist';
type Run=(a:Action,p?:Payload)=>void;
export const roads:Record<GuideID,{name:string,place:Page,desc:string}>={pilgrim:{name:'云游访道',place:'travel',desc:'沿路访人，寻一份可顺道送达的委托。'},herbalist:{name:'行医炼丹',place:'market',desc:'采一株晨露草，在药市衡量炼丹与卖出的身价。'},duelist:{name:'以武会友',place:'combat',desc:'邀同地修士切磋，看对手出招，再决定应对。'}};
const h=(v:unknown)=>typeof v==='number'?v.toLocaleString('zh-CN'):show(v);
export function Routes({s,guide,select,go}:{s:Snapshot|null,guide:GuideID,select:(k:GuideID)=>void,go:(p:Page)=>void}){
 const path=s?.paths?.find(v=>v.id===guide);
 return <div className="routes"><div className="sectionTop"><div><p className="eyebrow">行踪 · 不限门径</p><h2>此行所向</h2></div><small>随时换路，不锁职业</small></div><div className="pathList">{(Object.keys(roads) as GuideID[]).map(k=><button key={k} aria-pressed={guide===k} onClick={()=>select(k)}><Sigil kind={k}/><span>{roads[k].name}</span></button>)}</div><p>{roads[guide].desc} <button className="linkBtn" onClick={()=>go(roads[guide].place)}>查看去处 ›</button></p>{path&&<details className="steps"><summary>{path.title} · {path.complete?'已达成':path.steps.filter(v=>v.current>=v.target).length+'/'+path.steps.length+' 项达成'}</summary><ul>{path.steps.map(v=><li key={v.label}>{v.label} <b>{h(v.current)} / {h(v.target)}</b></li>)}</ul></details>}</div>;
}
export function Favor({s,may,run}:{s:Snapshot,may:boolean,run:Run}){
 const f=s.favor;if(!f||!f.active&&!f.note)return null;const n=s.regions.find(r=>r.id===f.to);
 return <section className="favor"><p className="eyebrow">行脚托书</p>{f.active?<><h3>{f.patronName}的托书</h3><p>送到 {n?.known!==false&&n?.name?n.name:'未踏之地 #'+f.to} · 截止第 {f.deadline} 时 · 余 {Math.max(0,f.deadline-s.tick)} 时</p><p>{f.note}</p><div className="buttons"><button disabled={!may||!f.ready} onClick={()=>run('Deliver',{})}>交付托书</button><details><summary>退还托书</summary><button disabled={!may} onClick={()=>run('Abandon',{})}>确认放弃委托</button></details></div></>:<p>{f.note}</p>}</section>;
}
export function Market({s,may,run}:{s:Snapshot|null,may:boolean,run:Run}){
 const m=s?.market;if(!m)return <p>尚未获得药市行情。</p>;const e=m.enabled;
 return <><p className="eyebrow">贰 · 药市 / APOTHECARY</p><h2>山镇药行</h2><p>报价只属脚下这座柜台。买价是你付的钱，卖价是你收的钱；药行开张后，乡民每日交草、炼药、求医。</p><div className="purse"><span>随身灵钱 <b>{h(m.coins)}</b></span><span>晨露草 <b>{h(m.herbs)}</b></span><span>丹药 <b>{h(m.elixirs)}</b></span></div>
 {(['herb','elixir'] as const).map((k,i)=>{const label=i?'丹药':'晨露草';return <article className="marketRow" key={k}><div><h3>{i?'清露散':label}</h3><small>柜存 {h(m.stock[k])} · 买 {h(m.quotes[k].buy)} / 卖 {h(m.quotes[k].sell)} 灵钱</small></div><div className="buttons"><button disabled={!may||!(i?e.buyElixir:e.buyHerb)} onClick={()=>run('Trade',{item:k,side:'buy'})}>购入{label}</button><button disabled={!may||!(i?e.sellElixir:e.sellHerb)} onClick={()=>run('Trade',{item:k,side:'sell'})}>卖出{label}</button></div></article>})}
 <h3 className="subTitle">炉边</h3><div className="choiceGrid"><div><button disabled={!may||!e.brew} onClick={()=>run('Brew',{})}>开炉炼丹</button><small>2 株晨露草 · 2 时</small></div><div><button disabled={!may||!e.take} onClick={()=>run('TakeElixir',{})}>服用丹药</button><small>1 剂 · 1 时；疲劳或受伤时可服</small></div></div>
 <details className="marginal"><summary>柜台账簿与乡民需求</summary><p>柜台灵钱 {h(m.shopCoins)} · 你已炼 {h(m.brewed)} 剂 · 交易净收入 {h(m.netSales)} 灵钱</p><p>乡民交草 {h(m.npcGathered)} · 药铺炼制 {h(m.npcBrewed)} · 济治 {h(m.npcUsed)} · 缺药或缺钱 {h(m.unmet)}。交易逐件成交，每次耗 1 时。</p></details></>;
}
export function Combat({s,may,run}:{s:Snapshot|null,may:boolean,run:Run}){
 const c=s?.combat;if(!c)return <p>尚未获得切磋情报。</p>;const duel=!!c.active;return <><p className="eyebrow">叁 · 比试 / DUEL</p><h2>{duel?'招间论道':'论剑坪'}</h2>
 {duel?<><p>与 {c.enemy} 切磋 · 第 {h(c.round)} 回合。每次只出一招，双方结算后再选。</p><div className="fighters">{[[s?.player.name,c.hp,c.maxHp,c.spirit],[c.enemy,c.enemyHp,c.enemyMaxHp,c.enemySpirit]].map(([who,hp,max,mp],i)=><article key={i}><small>{i?'对手':'我方'}</small><h3>{who}</h3><p>气血 {h(hp)} / {h(max)} · 灵息 {h(mp)}</p><progress aria-label={i?'对手气血':'我方气血'} max={Number(max)||1} value={Number(hp)||0}/></article>)}</div>
 <p className="forecast"><strong>观势</strong> {c.intent} </p><div className="choiceGrid">{c.moves?.map(m=><div key={m.id}><button data-move={m.id} disabled={!may||!m.enabled} onClick={()=>run('CombatTurn',{move:m.id})}>{m.label}</button><small>{m.tip}</small></div>)}</div>{c.lastMove&&<p className="receipt">{c.lastMove}</p>}</>:<><p>看对手架势决定攻守，亦可认输。{c.risk}</p>{c.opponents?.length?c.opponents.map(o=><article className="marketRow" key={o.id}><div><h3>{o.name}</h3><small>{o.style} · 气血 {h(o.hp)}</small></div><button disabled={!may||!c.canChallenge} aria-label={'与'+o.name+'发起切磋'} onClick={()=>run('Challenge',{npc:o.id})}>发起切磋</button></article>):<p className="empty">此地无人应战，可在山河中前往邻地。</p>}</>}
 <p className="marginal">切磋 {h(c.finished)} 场 · 胜 {h(c.wins)} 场{c.lastResult?' · '+c.lastResult:''}</p></>;
}
