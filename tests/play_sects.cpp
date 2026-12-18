#include "ascension/slice.hpp"
#include <iostream>
using asc::slice::J;using asc::slice::Session;using asc::slice::Error;using asc::U;
namespace {
unsigned checks=0;
void ok(bool test,const char*s){++checks;if(!test)throw std::runtime_error(s);}
void act(Session&s,const char*c,unsigned id){s.action(c,{{"id",id}});s.sects_check();}
J school(Session&s,unsigned id){return s.sects_view().at("schools").at(id-1);}
void deny(Session&s,const char*c,J p,const char*e){auto h=s.hash();auto t=s.tick;try{s.action(c,p);throw std::runtime_error("unexpected acceptance");}catch(const Error&x){ok(x.what()==std::string(e),"error code");}ok(s.tick==t&&h==s.hash(),"atomic denial");}
void trail(){
 Session s(101);
 ok(s.sects.empty()&&s.sects_view()["schools"].size()==3&&s.sects.empty(),"read-only distinct public schools");
 ok(school(s,2)["stock"].is_null()&&school(s,2)["steward"].is_null(),"remote stock/steward private");
 deny(s,"SectJoin",J::object(),"BAD_PAYLOAD");deny(s,"SectJoin",{{"id",4}},"BAD_PAYLOAD");deny(s,"SectJoin",{{"id",2}},"SECT_AWAY");
 act(s,"SectJoin",1);deny(s,"SectJoin",{{"id",1}},"SECT_ENROLLED");deny(s,"SectTrain",{{"id",1}},"SECT_MERIT");
 auto pool=s.terrain.first_pool(1,asc::map::Resource::herb);auto n=s.terrain.pool(pool)->stock;act(s,"SectDuty",1);
 ok(s.terrain.pool(pool)->stock+1==n&&school(s,1)["merit"]==1&&school(s,1)["stock"]==1,"labor converts actual plant to finite store");
 s.player.c.fatigue_bp=500;act(s,"SectTrain",1);
 ok(s.tick==6&&s.player.c.progress_q==12&&s.player.c.fatigue_bp==100&&school(s,1)["stock"]==0&&school(s,1)["merit"]==0,"medicine lesson restores fatigue and adds capped progress");
 deny(s,"SectTrain",{{"id",1}},"SECT_MERIT");
 act(s,"SectDuty",1);ok(school(s,1)["rank"]=="入室弟子","rank earned by two services");
 s.player.region=6;deny(s,"SectJoin",{{"id",2}},"SECT_ENROLLED");act(s,"SectLeave",1);act(s,"SectJoin",2);
 deny(s,"SectTrain",{{"id",2}},"SECT_MERIT");act(s,"SectDuty",2);act(s,"SectTrain",2);
 ok(s.player.c.progress_q==34&&s.player.c.fatigue_bp==400,"forge lesson distinct yield and cost");
 s.player.region=1;act(s,"SectLeave",2);act(s,"SectJoin",1);ok(school(s,1)["merit"]==1&&school(s,1)["rank"]=="入室弟子","rejoin retains earned credit not duplicated");
 act(s,"SectTrain",1);ok(s.player.c.progress_q==52&&school(s,1)["merit"]==0,"senior earns bonus");
}
void ward(){
 Session s(7);s.player.region=16;act(s,"SectJoin",3);auto n=s.pantry[16];auto u=s.food_used[16];act(s,"SectDuty",3);
 ok(s.pantry[16]+1==n&&s.food_used[16]==u+1&&school(s,3)["stock"]==1,"grain preserved exactly");
 s.player.c.fatigue_bp=250;s.player.c.progress_q=asc::cult::threshold(s.player.c.realm)-3;act(s,"SectTrain",3);
 ok(s.player.c.progress_q==asc::cult::threshold(s.player.c.realm)&&s.player.c.fatigue_bp==50,"ward gain capped at boundary");
 s.pantry[16]=8;deny(s,"SectDuty",{{"id",3}},"SECT_RESOURCE");
}
void succession(){
 Session a(101);a.advance(24);auto &home=a.sects["houses"][0];auto first=home.at("seats").at(0).at(0).get<U>();
 ok(first>1,"actual incumbent");auto &actor=a.people.at(a.byid.at(first));actor.c.alive=false;
 // Simulate the legacy history of fourteen valid duties, then process only
 // the first dawn following the elder's death; inspect the exact transfer.
 a.tick=24*16;home["npcDuty"]=14;home["npcTrain"]=0;home["retired"]=0;
 for(auto&m:home["seats"]){m[1]=0;m[2]=0;}home["seats"][0][1]=14;home["seats"][0][2]=14;a.sects["dawn"]=24*15;
 a.sects_check();a.sects_day();a.sects_check();auto r=school(a,1);
 ok(r["funeralUse"]==14&&r["stock"].get<U>()<=1&&r["enabled"]["join"]==true,"settle old rights and reopen stores; no reward invented");
}
void unattended(){
 Session a(101),b(101);a.advance(24*30);for(unsigned k=0;k<30;++k){b.advance(9);b.advance(15);}
 a.sects_check();ok(a.hash()==b.hash(),"world fragment independent");ok(a.sects_view()["member"]==0,"idle player remains free");
 U w=0,t=0;for(auto&h:a.sects.at("houses")){U made=h.at("npcDuty"),used=h.at("npcTrain");ok(made>=used&&made-used<=16&&h.at("duty")==0&&h.at("train")==0,"NPC-only bounded ledger");w+=made;t+=used;
 for(auto&s:h.at("seats")){U id=s[0];ok(!id||a.byid.contains(id),"a real NPC member");}}
 ok(w>0&&t>0,"NPC operates and trains");std::cout<<"seed101 month duties="<<w<<" lessons="<<t<<"\n";
 auto frozen=a.sects;auto serial=a.serial;a.sects_day();ok(a.sects==frozen&&a.serial==serial,"no double settlement");
 auto corrupt=[&](auto f){a.sects=frozen;f(a.sects);try{a.sects_check();throw std::runtime_error("accepted invalid ledger");}catch(const Error&e){ok(std::string(e.what())=="SAVE_SECTS_INVARIANT","bad ledger");}};
 corrupt([](J&j){j["member"]=4;});corrupt([](J&j){j["houses"][0]["train"]=1;});corrupt([](J&j){j["houses"][1]["seats"][0][0]=1;});corrupt([](J&j){j["dawn"]=23;});
 Session old(5);old.sectsEpoch=48;old.advance(48);ok(old.sects.empty(),"prospective migration");old.advance(24);old.sects_check();ok(old.sects["dawn"]==72,"first prospective midnight");
}
}
int main(){try{trail();ward();unattended();succession();std::cout<<checks<<" sect checks passed\n";return 0;}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}
