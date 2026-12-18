'use strict';
const {TextDecoder}=require('node:util');
const MAX=1048576;
class Decoder {
 constructor(onFrame){this.onFrame=onFrame;this.header=Buffer.alloc(4);this.h=0;this.body=null;this.off=0;this.decoder=new TextDecoder('utf-8',{fatal:true});}
 push(input){let p=0;while(p<input.length){if(!this.body){const take=Math.min(4-this.h,input.length-p);input.copy(this.header,this.h,p,p+take);this.h+=take;p+=take;if(this.h!==4)continue;const len=this.header.readUInt32BE();if(len===0||len>MAX)throw Error('BAD_FRAME_SIZE');this.body=Buffer.allocUnsafe(len);this.off=0;this.h=0;}const n=Math.min(this.body.length-this.off,input.length-p);input.copy(this.body,this.off,p,p+n);p+=n;this.off+=n;if(this.off===this.body.length){const v=JSON.parse(this.decoder.decode(this.body));this.body=null;if(!v||typeof v!=='object'||Array.isArray(v))throw Error('BAD_FRAME');this.onFrame(v);}}}
}
function encode(obj){const raw=Buffer.from(JSON.stringify(obj));if(!raw.length||raw.length>MAX)throw Error('BAD_FRAME_SIZE');const frame=Buffer.allocUnsafe(4+raw.length);frame.writeUInt32BE(raw.length);raw.copy(frame,4);return frame;}
const nat=(v,lo,hi)=>Number.isSafeInteger(v)&&v>=lo&&v<=hi,plain=v=>v!==null&&typeof v==='object'&&!Array.isArray(v),slot=v=>typeof v==='string'&&/^[A-Za-z0-9_]{1,32}$/.test(v),name=v=>typeof v==='string'&&v.trim().length>0&&[...v].length<=24&&!/[\u0000-\u001F\u007F]/.test(v);
const school=v=>nat(v,1,3);
const validators={SectJoin:{id:school},SectLeave:{id:school},SectDuty:{id:school},SectTrain:{id:school},
 RuinSurvey:{},RuinStudy:{id:v=>nat(v,1,Number.MAX_SAFE_INTEGER)},RuinHarvest:{id:v=>nat(v,1,Number.MAX_SAFE_INTEGER)},
 TaleSeek:{},TaleGive:{id:v=>nat(v,1,Number.MAX_SAFE_INTEGER)},TaleGuide:{id:v=>nat(v,1,Number.MAX_SAFE_INTEGER)},
 FreightAccept:{to:v=>nat(v,1,32)},FreightDeliver:{},FreightCancel:{},CondenseSand:{},ForgeSieve:{},SiftHerbs:{},
 GuildJoin:{},GuildLeave:{},GuildAid:{},GuildClaim:{},
 Commission:{npc:v=>nat(v,2,1000000)},Deliver:{},Abandon:{},Challenge:{npc:v=>nat(v,2,1000000)},CombatTurn:{move:v=>['strike','guard','art','relic','flee','yield'].includes(v)},Brew:{},TakeElixir:{},Trade:{item:v=>['herb','elixir'].includes(v),side:v=>['buy','sell'].includes(v)},
 NewGame:{seed:v=>nat(v,0,2147483647),name},Advance:{hours:v=>nat(v,1,8640)},Pause:{paused:v=>typeof v==='boolean'},Move:{to:v=>nat(v,0,0x7fffffff)},Gather:{},Work:{},Cultivate:{hours:v=>nat(v,1,720),manual:v=>v==='breath'||v==='stillness'},Rest:{hours:v=>nat(v,1,720)},Breakthrough:{},Interact:{npc:v=>nat(v,2,1000000)},Learn:{npc:v=>nat(v,2,1000000)},Save:{slotId:slot},Load:{slotId:slot,previous:v=>typeof v==='boolean'}
};
function checkedAction(action,payload,tick){if(typeof action!=='string'||!Object.hasOwn(validators,action)||!plain(payload)||!nat(tick,0,Number.MAX_SAFE_INTEGER))throw Error('INVALID_UI_REQUEST');const fields=validators[action];for(const k of Object.keys(payload))if(!Object.hasOwn(fields,k))throw Error('UNKNOWN_FIELD');for(const [k,f] of Object.entries(fields)){if(((k==='name'&&action==='NewGame')||(k==='npc'&&action==='Challenge')||(k==='previous'&&action==='Load')||(k==='manual'&&action==='Cultivate'))&&!Object.hasOwn(payload,k))continue;if(!f(payload[k]))throw Error('INVALID_'+k.toUpperCase());}return {action,payload:{...payload},expectedTick:tick};}
module.exports={Decoder,encode,checkedAction,MAX};
