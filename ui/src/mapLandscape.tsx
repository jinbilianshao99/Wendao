import React from 'react';
// All scenery is original vector work. This painted ground is not the routing model.
const rand=(a:number)=>{let n=a|0;return ()=>{n=(Math.imul(1664525,n)+1013904223)|0;return (n>>>0)/4294967296}};
const fmt=(n:number)=>n.toFixed(1);
function Peak({x,y,w,h,seed,pale=false}:{x:number;y:number;w:number;h:number;seed:number;pale?:boolean}){
 const r=rand(seed),sil:string[]=[],div=22,crest=.3+r()*.38,pts:number[][]=[];
 for(let i=0;i<=div;i++){const t=i/div,z=t<crest?t/crest:(1-t)/(1-crest),j=(Math.sin(t*18+seed)*.08+r()*.14)*Math.sin(Math.PI*t),p=[(t-.5)*w,-h*(Math.pow(Math.max(0,z),.78)+j)];pts.push(p);sil.push(p.map(fmt).join(','));}
 const veins=pts.slice(2,-2).filter((_,i)=>i%2===0).map(([a,b])=>{const d=(a/w)*9+3+r()*5;return 'M'+fmt(a)+','+fmt(b+2)+' q'+fmt(-3+r()*5)+','+fmt(-b*.19)+' '+fmt(d)+','+fmt(-b*.33)+' t'+fmt(d+4)+','+fmt(-b*.37)});
 return <g transform={'translate('+x+' '+y+')'} opacity={pale?.58:.88}><path d={'M'+sil.join(' L')+' Q0,8 '+sil[0]+'Z'} fill={pale?'url(#skyRidge)':'url(#jadeRidge)'}/><path d={'M'+sil.join(' L')} fill="none" stroke={pale?'#9ba993':'#586e61'} strokeWidth={pale?.9:1.35} strokeLinejoin="round"/><path d={'M'+pts[Math.floor(crest*div)].map(fmt).join(',')+' q-2,'+fmt(h*.18)+' '+fmt(w*.03)+','+fmt(h*.32)+' t'+fmt(w*.08)+','+fmt(h*.32)+' q'+fmt(w*.10)+','+fmt(h*.19)+' '+fmt(w*.25)+','+fmt(h*.3)+' Q'+fmt(w*.07)+',-4 '+fmt(-w*.07)+',-10 q'+fmt(-w*.09)+','+fmt(-h*.22)+' '+fmt(w*.01)+','+fmt(-h*.42)+'Z'} fill="#617969" opacity={pale?.10:.16}/>{veins.map((d,i)=><path key={i} d={d} fill="none" stroke={pale?'#819583':'#496454'} opacity={.33+i%3*.13} strokeWidth={.65+i%2*.45}/>)}</g>
}
const peaks=[[-10,169,157,90],[65,153,140,81],[127,146,130,48],[166,147,114,66],[222,125,118,58],[325,94,145,61],[406,89,152,54],[492,92,120,65],[550,106,119,51],[678,74,188,66],[814,85,171,62],[945,94,210,71],[48,185,139,74],[104,172,122,72],[182,158,126,58],[270,136,91,47],[376,128,171,83],[480,128,147,77],[572,139,155,69],[660,128,139,64],[818,112,141,62],[925,117,150,56],[-23,419,150,93],[53,442,142,82],[109,457,136,81],[154,484,132,83],[234,512,162,62],[301,548,158,69],[824,299,135,82],[915,288,168,107],[1000,290,132,66],[793,324,117,52],[863,337,135,57],[971,325,144,84],[762,496,128,46],[829,502,130,74],[902,484,130,53],[983,475,176,64]];
const river='M-80 223 C15 199 60 220 127 217 S246 176 297 192 S334 254 385 247 S448 199 501 215 S558 277 623 279 S728 263 746 305 S713 359 737 393 S833 403 854 446 S854 486 895 509 S965 529 1032 577';
const feeder='M355 -16 C344 28 330 49 346 73 S405 98 397 128 S350 161 365 186 S405 219 385 247';
const tributary='M-24 514 C42 498 54 458 97 439 S172 437 206 404 S245 376 292 389 S330 412 374 390 S423 353 461 357 S534 381 579 346 S644 313 702 308 S726 315 746 305';
const treeBands=[[44,182,105],[242,149,88],[487,152,112],[862,144,79],[655,239,134],[84,373,82],[300,443,100],[780,345,91],[570,482,122],[916,398,100],[347,291,78],[611,105,103]];
export const Landscape=React.memo(function Landscape(){
 return <g aria-hidden="true" pointerEvents="none">
 <defs>
 <linearGradient id="paperSky" x2=".85" y2="1" gradientUnits="objectBoundingBox"><stop stopColor="#e6e7d5"/><stop offset=".37" stopColor="#f8efd9"/><stop offset="1" stopColor="#e8e3c8"/></linearGradient>
 <linearGradient id="jadeRidge" x2=".14" y2="1"><stop stopColor="#687e70"/><stop offset=".29" stopColor="#9ba994"/><stop offset=".68" stopColor="#c6cbb3"/><stop offset="1" stopColor="#dedfc8" stopOpacity=".1"/></linearGradient>
 <linearGradient id="skyRidge" x2=".1" y2="1"><stop stopColor="#9ba995"/><stop offset=".75" stopColor="#ccd1b9"/><stop offset="1" stopColor="#dfdfc9" stopOpacity=".12"/></linearGradient>
 <pattern id="atlasPaper" patternUnits="userSpaceOnUse" width="28" height="32"><path d="M0 4l5 1m4 16 3-.5m11 8 4 .5M16 7l3 1" fill="none" stroke="#958968" strokeWidth=".55" opacity=".30"/><circle cx="7" cy="28" r=".6" fill="#9e977c" opacity=".36"/></pattern>
 <pattern id="atlasWater" patternUnits="userSpaceOnUse" width="21" height="7"><path d="M0 3q4-2 8 0t7 0" fill="none" stroke="#719687" strokeWidth=".75"/></pattern>
 <g id="atlasFir"><path d="M0 1 0-12" stroke="#5e6e55" strokeWidth="1.1"/><path d="M0-13l-3 5 2-1-4 5 4-1-6 5 6-1 7-1-5-3 3 0-4-4 2 0Z" fill="#688267"/></g>
 <g id="atlasReed"><path d="M0 0q0-5-3-9M0 0q3-7 6-8M0 0q1-8-1-11m-6 13 12-.5" stroke="#82947b" fill="none" strokeWidth="1.2"/></g>
 </defs>
 <path fill="url(#paperSky)" d="M-2-2h1004v564H-2Z"/>
 <g fill="none" strokeLinecap="round">
 {[river,feeder,tributary].map((d,i)=><g key={i}><path d={d} stroke="#a8b7a3" strokeWidth={20-i*5} opacity=".64"/><path d={d} stroke="#d8e4d2" strokeWidth={17-i*5}/><path d={d} stroke="#a5c4b7" strokeWidth={12-i*4}/><path d={d} stroke="#e7ead6" strokeDasharray="22 9 7 10" strokeWidth=".9"/></g>)}
 </g>
 {peaks.map(([x,y,w,h],i)=><Peak key={i} x={x} y={y} w={w} h={h} seed={i*93+43} pale={i<12}/>)}
 {treeBands.map(([x,y,w],i)=>{const r=rand(i+124);return <g key={i} opacity=".72">{Array.from({length:Math.floor(w/6)},(_,j)=>{const xx=x+(r()-.5)*w,yy=y+(r()-.5)*13;return <use key={j} href="#atlasFir" transform={'translate('+fmt(xx)+' '+fmt(yy)+') scale('+fmt(.55+r()*.67)+')'}/>})}</g>})}
 {[[182,204],[216,405],[516,225],[690,282],[856,460],[56,222],[984,546]].map(([x,y],i)=><g key={i} opacity=".75">{[0,1,2,3,4].map(j=><use key={j} href="#atlasReed" transform={'translate('+(x+j*7)+' '+(y+Math.sin(j+i)*5)+')'}/>)}</g>)}
 <g fill="none" stroke="#8d9d88" strokeWidth="1" opacity=".38">{[[65,280,52],[332,172,40],[488,317,60],[697,185,46],[924,355,44],[240,439,50],[369,479,47],[657,415,71]].map(([x,y,w],i)=><g key={i} transform={'translate('+x+' '+y+')'}><path d={'M0 2q'+w/2+' -9 '+w+' 0m-'+w*.8+' 5q'+w*.38+' -5 '+w*.73+' 0'}/></g>)}</g>
 <rect width="1000" height="560" fill="url(#atlasPaper)"/>
 </g>
});
export function TerrainMark({terrain}:{terrain?:string}){switch(terrain){case '林地':return <><use href="#atlasFir" x="-5"/><use href="#atlasFir" x="4" y="3"/></>;case '山地':case '丘陵':return <path d="m-12 2 7-11 3 5 4-8L14 1l-7-3-4-5-4 8Z" fill="#59735e"/>;case '湿地':return <><use href="#atlasReed"/><path d="M-10 4q4-2 8 0t10 0" stroke="#647e73" fill="none"/></>;default:return <path d="m-11-2 8-4 9 1 7 4-9 4Zm3 1 8 3m-3-7 8 4" fill="#a1aa83" stroke="#748269" strokeWidth=".9"/>;}}
