'use strict';
const {test}=require('node:test'),assert=require('node:assert/strict'),{checkedAction}=require('../desktop/protocol.cjs');
test('宗门只允许提交已知门派编号；拒绝客户端指定奖励、库储或功帖',()=>{
 for(const action of ['SectJoin','SectDuty','SectTrain','SectLeave']){
  for(let i=1;i<=3;i++)assert.equal(checkedAction(action,{id:i},24).payload.id,i);
  for(const id of [0,4,1.1,'1',null])assert.throws(()=>checkedAction(action,{id},24));
  assert.throws(()=>checkedAction(action,{id:1,merit:10},24));
 }
});
