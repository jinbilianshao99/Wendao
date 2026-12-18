'use strict';
const {test}=require('node:test'),assert=require('node:assert/strict'),{checkedAction}=require('../desktop/protocol.cjs');
test('play06: only the bounded combat, medicine and letter vocabulary reaches the worker',()=>{
 for(const [a,p] of [['Commission',{npc:2}],['Abandon',{}],['Deliver',{}],['Challenge',{}],['Challenge',{npc:10}],['CombatTurn',{move:'yield'}],['CombatTurn',{move:'art'}],['Brew',{}],['Trade',{side:'sell',item:'elixir'}],['TakeElixir',{}]])assert.deepEqual(checkedAction(a,p,7),{action:a,payload:p,expectedTick:7});
 for(const [a,p] of [['Commission',{}],['Commission',{npc:-1}],['Deliver',{npc:2}],['Challenge',{npc:1}],['Challenge',{qty:99}],['CombatTurn',{move:'win'}],['Brew',{yield:12}],['Trade',{side:'sell',item:'money'}],['Trade',{side:'sell',item:'elixir',price:0}],['TakeElixir',{hp:1e9}]])assert.throws(()=>checkedAction(a,p,7));
});
test('play07: no UI-supplied reward, route, vote or inventory',()=>{
 for(const a of ['FreightCancel','FreightDeliver','CondenseSand','ForgeSieve','SiftHerbs','GuildJoin','GuildLeave','GuildAid','GuildClaim']){
  assert.deepEqual(checkedAction(a,{},5),{action:a,payload:{},expectedTick:5});
  assert.throws(()=>checkedAction(a,{amount:1},5));
 }
 assert.deepEqual(checkedAction('FreightAccept',{to:32},14).payload,{to:32});
 for(const p of [{},{to:0},{to:33},{to:3.1},{to:2,pay:300}])assert.throws(()=>checkedAction('FreightAccept',p,14));
});
