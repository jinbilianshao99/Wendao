import React from 'react';
// Original vector brushwork. A book illustration, never a source of game geography.
const ridge=(s:number,w:number,low:number,amp:number)=>{
 const v=Array.from({length:Math.ceil(w/5)+1},(_,i)=>{const x=i*5;const j=Math.sin(i*49.25+s)*.5+Math.sin(i*1.731+s)*.5;
 const y=low-amp*(.55+.21*Math.sin(x/67+s)+.16*Math.sin(x/29+s*3)+.15*Math.sin(x/111+s*.2)) +j*3.8;
 return [x,y] as const;});return v;};
export function Mountains({paper=false}:{paper?:boolean}){
 const layers=[{n:1,b:84,a:52,c:'#90a6a1',o:.29},{n:4,b:117,a:82,c:'#889e97',o:.46},{n:7,b:128,a:66,c:'#506e68',o:.56},{n:9,b:164,a:80,c:'#2b504c',o:.82}];
 return <svg className={'mountains '+(paper?'mapArt':'coverArt')} viewBox="0 0 640 170" preserveAspectRatio="xMidYMid slice" aria-hidden="true"><circle cx="410" cy="61" r="22" fill="#b56041" opacity=".82"/>
 {layers.map(({n,b,a,c,o})=>{const pts=ridge(n,640,b,a),d=pts.map(([x,y],i)=>(i?'L':'M')+x+','+y.toFixed(1)).join(' ');return <g key={n} opacity={o}><path d={d+'L640,176H0Z'} fill={c}/>{pts.filter(([x])=>x%15===0).map(([x,y],i)=><path key={x} d={'M'+x+' '+(y+2)+'q'+(-4-i%4)+' 7 '+(-8-i%5)+' '+(13+i%15)+'t-4 12'} stroke={paper?'#51645d':'#e6e3d1'} strokeWidth={.5+(i%3)*.35} fill="none" opacity=".43"/>)}</g>})}
 <g fill="none" stroke="#364f49" strokeWidth="1.3" opacity=".9"><path d="M449 32q4-4 9 1 4-7 9-6 M476 23q3-2 6 1 2-5 6-4 M431 40q3-2 6 1 3-5 6-3"/></g><g fill="#203f39" opacity=".88">{[528,539,552,561,572,589,599].map((x,i)=><path key={x} d={'M'+x+' '+(143+i%3*4)+'l-1 -23 -7 9 5 -10 -6 4 8 -15 8 14 -5 -3 6 10 -6 -3 1 17z'}/>)}</g></svg>;
}
export function Sigil({kind}:{kind:string}){
 const marks:Record<string,React.ReactNode>={world:<><path d="M3 8q8-3 15 1 7-4 15-1v19q-9-2-15 2-7-4-15-2zm15 2v17M6 16l4-4 4 5m9 3 2-5 4 5"/></>,sects:<><path d="M3 18q8-2 14-10l2-2q7 9 14 12H3zm5 9h21M10 18v8m5-8v8m6-8v8m5-8v8M5 30h26"/></>,ruins:<><path d="M4 27 13 11l4 5 5-9 9 20H4zm9 0 2-6 5-2 4 8m-4-8-.5 8M9 30h19"/></>,tales:<><path d="m6 27 7-12 5 6 6-11 7 17H6Zm8-16 2-3 2 1m2-3 2-2 2 1M8 30q8-2 12 0t10-1"/></>,freight:<><path d="M5 24c6 2 19 2 26-1l-5 6H11zM17 23V6l10 14H18M15 9l-7 11h7"/></>,guild:<><path d="M5 16q7-2 13-9 7 7 13 9H5zm3 11h21M11 17v10m14-10v10m-9-8h4v8h-4z"/></>,pilgrim:<><path d="M6 25l9-15 5 8 4-6 8 15M8 28q9-3 13 0t10 0"/><path d="m13 16 3-2 2 3"/></>,herbalist:<><path d="M10 29Q13 19 27 8M17 21C11 20 11 14 12 12c5 1 8 4 5 9Zm5-7c1-6 6-7 9-7-1 5-4 9-9 7ZM13 26c7-6 11-5 14-5-3 5-8 7-14 5Z"/></>,duelist:<><path d="m12 25 14-17 4-2-1 5-14 16zM10 21l9 8m-8-3-4 5m1-1 2 2"/></>,person:<><circle cx="18" cy="12" r="4"/><path d="M7 28q3-10 9-10l2 4 2-4q6 0 9 10Z"/></>,log:<><path d="M8 9h20v19H10V9m6 6h8m-8 5h8M8 9q-3 0-2 5h4"/></>};
 return <svg className="sigil" viewBox="0 0 36 36" fill="none" stroke="currentColor" strokeWidth="1.45" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true">{marks[kind]||marks.pilgrim}</svg>;
}
// Separate atlas marginalia: a calm estuary, a ferry, and an engraved compass.
// Stroke locations are fixed decorative art; travel routes are rendered separately above.
export function Estuary(){
 return <svg className="mountains estuary" viewBox="0 0 550 216" preserveAspectRatio="none" aria-hidden="true"><defs><linearGradient id="atlas-water" x2=".2" y2="1" gradientUnits="objectBoundingBox"><stop stopColor="#78988b" stopOpacity=".38"/><stop offset="1" stopColor="#bccdc1" stopOpacity=".08"/></linearGradient></defs>
 <path d="M-28 16C63-3 78 32 124 25s64-31 119-16 76 10 96 7l-17 5c-53 5-82-19-125-8s-64 26-99 20S28 15-5 30Z" fill="#9aab99" opacity=".33"/>
 <g fill="#7f9a88" opacity=".31"><path d="M341 11l11-5 9 1 10-6 19-3 8 6 16-1 10 7 10-2 17 8 5 9 19 4 6 5 29 8 13 9 26 5v12c-27-12-65-12-83-21-26-13-41-14-59-20-20-7-50-13-66-16Z"/><path d="m407 9 10-3 14 5 10-2 11-5 12 6 17 6 11 9 15 2 18 8 25 16v11l-20-6-23-13-20-8-13-9-25-6-15-10Z"/></g>
 <path fill="url(#atlas-water)" d="M-8 137c42-22 78-11 116-25 50-20 88-6 120-18-27 19-81 11-100 23-16 10 10 17 22 21 29 10 67 4 89 1 33-4 65 6 101 6 47 1 54-10 103-9-51 6-60 15-100 16-36 2-58-5-94-3s-65 13-115 6c-48-7-69-2-104 11l-40 13Z"/>
 <g stroke="#839c8b" fill="none" opacity=".58" strokeWidth=".9"><path d="M0 178q34-20 72-21m22 1 30-2M53 167q24-5 47-4m65-8q38 1 56-2m27-4 19-1m133-7 26-5M7 140l22-6 12-1m110-13 26-3"/><path d="M12 195c16 2 38 2 52 0m7 3 15 0m-72-8 23-1" /></g>
 <g transform="translate(27 168)" fill="#506f60" opacity=".82"><path d="M0 17q15 4 37-1-4 6-14 7l-15-1Z"/><path d="M13 16q1-10 8-9 7-1 10 9l-3 1q-1-8-7-8-5 0-6 8z"/><path d="m6 16 1-4-1-3 2-1 3 4-2 3v2z"/><path d="m4 8 13 18-1 1L3 8z"/></g>
 <g transform="translate(519 25)" fill="none" stroke="#6e8571" opacity=".8"><circle r="9" strokeWidth=".7"/><path d="M0-13v25m-12-12h24" strokeWidth=".55"/><path d="m0-9 2 8-2-1-2 1Z" fill="#6e8571"/></g></svg>
}

// Original ink vignette for the exploration folio. It depicts no actual map coordinates.
export function CliffScroll(){
 return <svg className="cliffScroll" viewBox="0 0 420 124" preserveAspectRatio="xMidYMid slice" aria-hidden="true" focusable="false">
 <path fill="#f2e9d1" d="M0 0h420v124H0z"/><circle cx="287" cy="30" r="15" fill="#b16b49" opacity=".75"/>
 <g fill="#94a89e" opacity=".42"><path d="M0 60 36 44 50 47 74 27 90 31 101 26 116 35 135 31 151 45 176 38 191 40 210 28 222 32 242 19 254 21 272 12 286 18 306 36 322 34 340 49 357 46 388 64 420 56V91H0z"/><path d="M0 83 39 78 66 61 83 66 96 57 115 60 145 44 160 48 176 44 195 57 204 54 228 69 252 65 277 73 311 62 337 71 365 65 399 79 420 74v19H0z"/></g>
 <path d="m0 40 27-9 20-20 20 2 16-10 18 1 12 26 18 7 4 21 22 8 6 17 26 10-37 10-34-5-36 11L0 104z" fill="#60786c"/><g stroke="#314d43" opacity=".5" fill="none"><path d="m25 70 25-43 14-8m-28 58 25-28 14-23m-8 45 21-28 6-17m-6 49 14-16 0-16m8 31 8-12m6 21 8-11"/><path d="m5 88 21-32m121 42 13-7m38-56 6-3 7 1 7-6"/></g>
 <path d="M420 39q-17-9-30 2l-9-4-21 15-13-7-24 18-3 13-17 3-16 16-30 10-12 19h175Z" fill="#375648"/>
 <path d="M0 108c48-3 93 4 134-2 47-8 82 3 111-4l24-8c-10 9-34 15-60 16-52-1-85 5-112 14H0Z" fill="#aec0aa"/>
 <path d="M95 124c4-8 20-10 30-15 5-3 1-7-6-9s-24-1-23-7 14-8 18-11" fill="none" stroke="#e9d6a9" strokeWidth="2.8" strokeLinecap="round"/>
 <g fill="#243f35"><path d="m337 87 3-23-6-4-8 1 4-3 7-1 6 4 1-8-4-6-8 1 7-5 7 4 4 9 6-10 9-3-5 5-6 2-6 13-1 24z"/><path d="M317 62q2-6 8-6 5-6 10-2l7 5q-6-2-10 1l-8-1zM328 49q4-7 12-9 8 1 12 8l-12-2zM350 48q6-8 15-9 6-1 11 4l-12 2-8 1z"/></g></svg>
}
