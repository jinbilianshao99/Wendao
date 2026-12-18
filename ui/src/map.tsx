import React,{useEffect,useId,useLayoutEffect,useMemo,useRef,useState} from 'react';
import type {Region} from './types';
import {Landscape,TerrainMark} from './mapLandscape';
import './mapAtlas.css';

type Spot=Region&{province?:string;landmark?:string;travelHours?:number|null;travelPath?:number[]};
type Seat={id:number;x?:number;y?:number};
type Roll=Seat&{publicName?:string;province?:string};
const registers:Record<string,string>={'药津':'#4f705b','炉汊':'#925c40','雁堰':'#746248','萍海':'#406c73'};
type XY={x:number;y:number};
type Camera=XY&{z:number};
const seats:Record<number,{sect:string;town:string;glyph:string}>={1:{sect:'照芦山房',town:'白露药镇',glyph:'芦'},6:{sect:'听炉院',town:'双砧驿',glyph:'炉'},16:{sect:'候汐观',town:'隙泉台',glyph:'汐'}};
const W=1000,H=560,whole:Camera={x:W/2,y:H/2,z:1},clamp=(n:number,l:number,h:number)=>Math.min(h,Math.max(l,n));
const at=(r:Seat):XY=>({x:58+clamp(r.x??(r.id%8)*16,0,125)*7.06,y:49+clamp(r.y??Math.floor(r.id/8)*16,0,62)*7.44});
function constrain(c:Camera):Camera{const z=clamp(c.z,1,4),w=W/z/2,h=H/z/2;return {x:clamp(c.x,w,W-w),y:clamp(c.y,h,H-h),z}}
function route(a:XY,b:XY,id:number){const dx=b.x-a.x,dy=b.y-a.y,n=Math.max(1,Math.hypot(dx,dy)),bend=Math.min(n*.08,16)*(id%2?1:-1);return 'M'+a.x+' '+a.y+' Q'+((a.x+b.x)/2-dy/n*bend)+' '+((a.y+b.y)/2+dx/n*bend)+' '+b.x+' '+b.y}
const display=(r:Spot)=>r.known===false||!r.name?'未踏之地 #'+r.id:r.name;
// Each public house uses its own silhouette: reed pavilion, twin-furnace workshop, tide observatory.
function SeatSign({id}:{id:number}){return <g stroke="#4d5545" strokeWidth=".9" strokeLinejoin="round" fill="#e9dfbf">{id===1?<><path d="M-14 4h28L12 7h-24Z" fill="#8c927b"/><path d="M-9-4h18v9H-9Z"/><path d="M-13-3Q-6-4 0-10 6-4 13-3L9-1H-9Z" fill="#526653"/><path d="M-7 0v4m3-4v4m4-4v4m4-4v4m3-4v4"/><path d="m-15 4-2-5m2 5 2-5" stroke="#7d9372"/></>:id===6?<><path d="m-15 7 2-10 6-4 3 12h3l1-9 6-4 3 14Z" fill="#a99979"/><path d="m-11-5-.5-8 3-1 1 8m10 1 1-8 3-1 1 7" fill="#70786a"/><path d="m-10 6 1-5 3 0 1 5m7 0 1-5h2l2 4" fill="#87503f"/></>:<><path d="M-11 7H11L9 9H-9Z"/><path d="M-6-4H6V6H-6Z"/><path d="M-8-5Q-5-5 0-10 5-5 8-5L6-3H-6Z" fill="#425c55"/><path d="M-11 0q6-2 11-7 6 5 11 7l-3 1H-9Z" fill="#63796a"/><path d="M0-10v-5m-1 0 6 2-4 1" fill="#9a6d46"/><path d="M-4 2v3m4-3v3m4-3v3"/></>}</g>}
export function WorldMap({regions,here,selected,onSelect,publicSeats=[],publicRolls=[]}:{regions:Spot[];here:number;selected:number;onSelect:(n:number)=>void;publicSeats?:Seat[];publicRolls?:Roll[]}){
 const id=useId(),section=useRef<HTMLDivElement>(null),svg=useRef<SVGSVGElement>(null),[width,setWidth]=useState(720),[cam,setCam]=useState<Camera>(whole),[showRolls,setShowRolls]=useState(true),[rollPick,setRoll]=useState<number|null>(null),[showPaths,setShowPaths]=useState(true),[showSeats,setShowSeats]=useState(true),[seatPick,setSeat]=useState<number|null>(null),[dragging,setDrag]=useState(false);
 const drag=useRef<{id:number;start:XY;cam:Camera;width:number;height:number}|null>(null);
 const byId=useMemo(()=>new Map(regions.map(r=>[r.id,r])),[regions]);
 const seatList=useMemo(()=>{const allowed=new Map<number,Seat>();for(const a of [...regions,...publicSeats])if(seats[a.id]&&Number.isFinite(a.x)&&Number.isFinite(a.y))allowed.set(a.id,a);return [...allowed.values()]},[regions,publicSeats]);
 const rolled=showRolls?publicRolls.find(r=>r.id===rollPick):undefined;
 const target=byId.get(selected),local=byId.get(here),origin=local?at(local):whole;
 const zoom=(n:number)=>setCam(v=>constrain({...v,z:v.z*n}));
 const focusHome=()=>{setCam(constrain({...origin,z:1.8}));setSeat(null)};
 const prevHere=useRef(here);
 useEffect(()=>{if(here!==prevHere.current){prevHere.current=here;setSeat(null);setCam(v=>constrain({...origin,z:v.z}))}},[here,origin.x,origin.y]);
 useLayoutEffect(()=>{const el=svg.current;if(!el||typeof ResizeObserver==='undefined')return;const ro=new ResizeObserver(()=>setWidth(el.clientWidth||720));ro.observe(el);return ()=>ro.disconnect()},[]);
 const scale=W/Math.max(width,240)/cam.z,screen=(n:number)=>n*scale,w=W/cam.z,h=H/cam.z,left=cam.x-w/2,top=cam.y-h/2;
 const select=(n:number)=>{setSeat(null);setRoll(null);onSelect(n)};
 const coords=useMemo(()=>new Map(regions.map(r=>[r.id,at(r)])),[regions]);
 const paths=useMemo(()=>{const seen=new Set<string>();let list:{k:string;d:string;a:number;b:number}[]=[];for(const r of regions)for(const b of r.neighbors){const key=[Math.min(r.id,b),Math.max(r.id,b)].join('/');if(!seen.has(key)&&coords.has(b)&&b!==r.id){seen.add(key);list.push({k:key,d:route(coords.get(r.id)!,coords.get(b)!,r.id+b),a:r.id,b})}}return list},[regions,coords]);
 const marked=new Set<string>();const itinerary=target?.travelPath??((local?.neighbors??[]).includes(selected)?[here,selected]:[]);for(let i=1;i<itinerary.length;i++)marked.add([Math.min(itinerary[i-1],itinerary[i]),Math.max(itinerary[i-1],itinerary[i])].join('/'));
 // Allocate labels in screen pixels. Selected / current take priority; sites behind the fog never acquire private names.
 const nodes=useMemo(()=>[...regions].sort((a,b)=>(b.id===here?4:b.id===selected?3:b.known?2:1)-(a.id===here?4:a.id===selected?3:a.known?2:1)),[regions,here,selected]);
 const labels=new Map<number,{x:number;y:number;anchor:'start'|'end'|'middle'}>(),boxes:{x:number;y:number;w:number;h:number}[]=[];
 // Reserve the actual public architecture, its label and all known waypoint buttons.
 if(showSeats)for(const st of seatList){const p=at(st);boxes.push({x:p.x-screen(29),y:p.y-screen(60),w:screen(58),h:screen(46)})}
 for(const r of nodes){const p=at(r);boxes.push({x:p.x-screen(10),y:p.y-screen(9),w:screen(20),h:screen(18)})}
 for(const r of nodes){const p=coords.get(r.id)!;if(p.x<left-screen(5)||p.x>left+w+screen(5)||p.y<top-screen(5)||p.y>top+h+screen(5))continue;const size=screen(12.5),text=display(r),lw=Math.min(157,text.length*13+4)*scale;
 const opts:[number,number,'start'|'end'|'middle'][]=[[0,22,'middle'],[15,4,'start'],[-15,4,'end'],[0,-15,'middle'],[0,37,'middle']];
 for(const [dx,dy,anchor] of opts){const x=p.x+screen(dx),y=p.y+screen(dy),box={x:x-(anchor==='middle'?lw/2:anchor==='end'?lw:0),y:y-size,w:lw,h:size+screen(3)};if(box.x<left+2||box.x+lw>left+w-2||box.y<top+1||box.y+box.h>top+h-1||boxes.some(b=>box.x<b.x+b.w&&b.x<box.x+box.w&&box.y<b.y+b.h&&b.y<box.y+box.h))continue;labels.set(r.id,{x,y,anchor});boxes.push(box);break}}
 const rollLabels=new Map<number,{x:number;y:number;anchor:'start'|'end'|'middle'}>();
 if(showRolls){for(const r of [...publicRolls].sort((a,b)=>(a.id*13%31)-(b.id*13%31))){if(!r.publicName||byId.has(r.id)||(showSeats&&seats[r.id]))continue;
 const p=at(r),sw=screen(11),lw=(r.publicName.length*11+2)*scale;
 const opts:[number,number,'start'|'end'|'middle'][]=[[8,3,'start'],[-8,3,'end'],[0,15,'middle'],[0,-8,'middle']];
 for(const [dx,dy,anchor] of opts){const x=p.x+screen(dx),y=p.y+screen(dy),box={x:x-(anchor==='middle'?lw/2:anchor==='end'?lw:0)-screen(2),y:y-sw-screen(1),w:lw+screen(5),h:sw+screen(4)};
 if(box.x<left+screen(3)||box.x+box.w>left+w-screen(5)||box.y<top+screen(2)||box.y+box.h>top+h-screen(3)||boxes.some(b=>box.x<b.x+b.w&&b.x<box.x+box.w&&box.y<b.y+b.h&&b.y<box.y+box.h))continue;rollLabels.set(r.id,{x,y,anchor});boxes.push(box);break}}}
 const keyPan=(e:React.KeyboardEvent<SVGSVGElement>)=>{if(e.key==='Home'){e.preventDefault();focusHome();return}if(['+','=','-'].includes(e.key)){e.preventDefault();zoom(e.key==='-'?1/1.4:1.4);return}const ds:Record<string,[number,number]>={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]};if(ds[e.key]){e.preventDefault();const [dx,dy]=ds[e.key];setCam(v=>constrain({z:v.z,x:v.x+dx*W/v.z*.16,y:v.y+dy*H/v.z*.16}))}};
 const start=(e:React.PointerEvent<SVGSVGElement>)=>{if((e.target as Element).closest('[role=button]')||e.button!==0||cam.z<=1)return;const b=e.currentTarget.getBoundingClientRect();drag.current={id:e.pointerId,start:{x:e.clientX,y:e.clientY},cam,width:b.width,height:b.height};e.currentTarget.setPointerCapture(e.pointerId);setDrag(true)};
 const move=(e:React.PointerEvent<SVGSVGElement>)=>{const d=drag.current;if(!d||d.id!==e.pointerId)return;setCam(constrain({z:d.cam.z,x:d.cam.x-(e.clientX-d.start.x)*W/d.width/d.cam.z,y:d.cam.y-(e.clientY-d.start.y)*H/d.height/d.cam.z}))};
 const stop=()=>{drag.current=null;setDrag(false)};
 const keyed=(e:React.KeyboardEvent<SVGGElement>,f:()=>void)=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();e.stopPropagation();f()}};
 const speak=seatPick?seats[seatPick]:null;
 return <div className="fieldAtlas" ref={section} data-map-zoom={Math.round(cam.z*100)}>
 <div className="atlasMast"><span className="atlasStamp">舆<br/>图</span><div><span className="atlasKicker">山 川 图 志　 /　FIELD ATLAS</span><strong>沉璧川行旅图</strong></div><span className="atlasCount">已记 <b>{regions.filter(r=>r.known!==false&&r.name).length}</b> / 三十二境</span></div>
 <div className={'mapFrame paperMap'+(dragging?' atlasMoving':'')}>
 <svg ref={svg} className="atlasSurface" data-atlas-viewport="" viewBox={left+' '+top+' '+w+' '+h} tabIndex={0} role="group" aria-label="沉璧川地图，按加减缩放，方向键平移，Home 定位当前位置" aria-describedby={id} onKeyDown={keyPan} onPointerDown={start} onPointerMove={move} onPointerUp={stop} onPointerCancel={stop} onLostPointerCapture={stop}>
 <Landscape/>
 {showRolls&&<g aria-label="旧河籍公刊地名">{publicRolls.filter(r=>r.publicName).map(r=>{const p=at(r),active=rollPick===r.id,col=registers[r.province??'']??'#706c55',a=rollLabels.get(r.id),choose=()=>{setSeat(null);setRoll(r.id)};return <g key={r.id} data-map-register={r.id} className="atlasRegister" role="button" aria-label={'查旧河籍：'+r.publicName+'，'+(r.province??'')+'籍'} tabIndex={byId.has(r.id)?-1:0} onClick={choose} onKeyDown={e=>keyed(e,choose)}><title>{r.province}旧籍 · {r.publicName}，非实时情报</title><g transform={'translate('+p.x+' '+p.y+') scale('+scale+')'}><path d={r.province==='炉汊'?'m0-4.1 4.1 4.1L0 4.1-4.1 0Z':r.province==='雁堰'?'m0-4.3 4.5 7.6h-9Z':r.province==='萍海'?'M-4-3h8v6h-8Z':'M0-3.8a3.8 3.8 0 1 0 .01 0Z'} fill={active?col:'#f6edd7'} stroke={col} strokeWidth={active?1.9:1.25}/><circle r="7" className="registerHit"/></g>{a&&<text x={a.x} y={a.y} textAnchor={a.anchor} fontSize={screen(11)} fill={col} strokeWidth={screen(3)}>{r.publicName}</text>}</g>})}</g>}
 {showPaths&&<g className="atlasRoads" aria-hidden="true">{paths.map(p=><g key={p.k}><path d={p.d} stroke="#f6eed7" strokeWidth={screen(4)} fill="none"/><path d={p.d} stroke={marked.has(p.k)?'#914831':'#67715a'} strokeWidth={screen(marked.has(p.k)?2.3:1.6)} strokeDasharray={marked.has(p.k)?undefined:screen(3)+' '+screen(3)} fill="none"/></g>)}</g>}
 {showSeats&&seatList.map(r=>{const p=at(r),s=seats[r.id],x=p.x,y=p.y-screen(26),choose=()=>{setRoll(null);setSeat(r.id)};return <g key={r.id} role="button" tabIndex={0} aria-label={'查看山门公簿：'+s.sect} data-map-seat={r.id} className="atlasSeat" onClick={choose} onKeyDown={e=>keyed(e,choose)} transform={'translate('+x+' '+y+') scale('+scale+')'}><title>{s.town} · {s.sect}（公簿）</title><path d="M0 15V9" stroke="#96764b" strokeWidth="1.2"/><rect x="-15" y="-15" width="30" height="26" rx="4" fill={seatPick===r.id?'#ead09b':'#f4e7c5'} stroke="#897049"/>{<SeatSign id={r.id}/>}<text className="seatWord" y="-18" textAnchor="middle">{s.sect}</text></g>})}
 {nodes.map(r=>{const p=at(r),isHere=r.id===here,isDest=r.id===selected,ink=isHere?'#9b4033':r.known===false?'#7c806c':'#38604f';return <g key={r.id} className="atlasLocation" role="button" tabIndex={0} data-map-to={r.id} aria-label={'选择'+display(r)+(isHere?'，身处此地':'')} aria-pressed={isDest} onClick={()=>select(r.id)} onKeyDown={e=>keyed(e,()=>select(r.id))}><title>{display(r)}</title><g transform={'translate('+p.x+' '+p.y+') scale('+scale+')'}>{r.known&&r.terrain&&<g transform="translate(-16 -9) scale(.76)"><TerrainMark terrain={r.terrain}/></g>}{isDest&&<circle r="10" fill="none" stroke="#9a4031" strokeWidth="1.6"/>}<circle r={isHere?6:5} stroke={ink} fill={r.known===false?'#f2ead3':ink} strokeWidth="1.8"/>{isHere&&<circle r="1.8" fill="#fff3d7"/>}<circle r="10" className="hitRing"/></g></g>})}
 <g pointerEvents="none" aria-hidden="true">{nodes.map(r=>{const a=labels.get(r.id);return a&&<text key={r.id} x={a.x} y={a.y} textAnchor={a.anchor} className={'atlasName'+(r.id===here?' atlasHere':'')} fontSize={screen(12.5)} strokeWidth={screen(3.1)}>{display(r)}</text>})}</g></svg>
 <span aria-hidden="true" className="atlasNorth"><b>北</b><svg viewBox="0 0 20 28"><path d="m10 0 8 23-8-4-8 4Z" fill="#546857"/><path d="M10 0v19l-8 4Z" fill="#e5e5d0"/></svg></span></div>
 <div className="atlasTools" aria-label="舆图操作"><div className="atlasZoom"><button type="button" data-map-tool="zoom-out" aria-label="缩小地图" disabled={cam.z<=1} onClick={()=>zoom(1/1.4)}>−</button><span>{Math.round(cam.z*100)}%</span><button type="button" aria-label="放大地图" data-map-tool="zoom-in" disabled={cam.z>=4} onClick={()=>zoom(1.4)}>＋</button></div><button type="button" data-map-tool="home" onClick={focusHome}>定位</button><button type="button" data-map-tool="overview" onClick={()=>setCam(whole)}>全图</button><span className="atlasDivide"/><button type="button" data-map-tool="register" aria-pressed={showRolls} onClick={()=>{setShowRolls(v=>!v);setRoll(null)}}>旧河籍</button><button type="button" aria-pressed={showPaths} onClick={()=>setShowPaths(v=>!v)}>驿路</button><button type="button" aria-pressed={showSeats} onClick={()=>{setShowSeats(v=>!v);setSeat(null)}}>山门</button></div>
 {rolled&&<div aria-live="polite" className="atlasSeatNote atlasRollNote"><b>{rolled.province}河籍 · {rolled.publicName}</b><span>公开旧地名，仅供辨位。此条目不提供当前物资、人物或出发命令。</span><button aria-label="收起旧籍" onClick={()=>setRoll(null)}>收起</button></div>}
 {speak&&<div aria-live="polite" className="atlasSeatNote"><b>山门公簿 · {speak.sect}</b><span>驻地：{speak.town}。公簿只记山门方位，不代表已踏勘或可直接抵达。</span><button onClick={()=>setSeat(null)} aria-label="收起山门公簿">收起</button></div>}
 <div className="atlasFoot"><div><b className="atlasLocKey">●</b> 身在此处　<b>○</b> 未踏路标　<b>⌂</b> 山门公址</div><span className="mapMode">山水意绘 · 路线据行记</span></div>
 {showRolls&&publicRolls.length>0&&<div className="rollKey"><b>旧河籍</b><span>○ 药津</span><span>◇ 炉汊</span><span>△ 雁堰</span><span>▭ 萍海</span><i>公开地名，不代表已到访</i></div>}
 <small className="atlasHint" id={id}>点击路标选目的地，再点「前往此地」。放大后可拖动或用方向键移图。</small></div>
}
