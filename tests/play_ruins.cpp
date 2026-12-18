#include "ascension/slice.hpp"
#include <iostream>
#include <stdexcept>
using asc::slice::Session;using asc::slice::J;using asc::slice::Error;using asc::U;
namespace {
int checks=0;
void ok(bool yes,const char* why){++checks;if(!yes)throw std::runtime_error(why);}
void reject(Session& s,const char* op,const J& p,const char* msg){
 const auto h=s.hash();auto t=s.tick,rev=s.revision;
 try{s.action(op,p);throw std::runtime_error("accepted invalid action");}
 catch(const Error& e){ok(std::string(e.what())==msg,e.what());}
 ok(s.hash()==h&&s.tick==t&&s.revision==rev,"rejected command changed authority");
}
U survey(Session& s){s.action("RuinSurvey",J::object());s.ruins_check();return s.ruins_view().at("site").at("id").get<U>();}
void options(){
 Session a(101),b(101);auto h=a.hash();auto start=a.ruins_view();
 ok(a.ruins.empty()&&start.at("site").is_null()&&start["enabled"]["survey"]==true&&a.hash()==h,"read mutated or revealed site");
 reject(a,"RuinSurvey",{{"id",1}},"BAD_PAYLOAD");reject(a,"RuinStudy",{{"id",-1}},"BAD_PAYLOAD");
 reject(a,"RuinStudy",{{"id",1}},"RUIN_UNKNOWN");
 auto id=survey(a);auto v=a.ruins_view();ok(a.tick==2&&v.at("site").at("remaining")==1&&v["enabled"]["study"]==true,"actual survey");
 reject(a,"RuinStudy",{{"id",id+1}},"RUIN_STALE");reject(a,"RuinSurvey",J::object(),"RUIN_SURVEYED");
 a.action("RuinStudy",{{"id",id}});a.ruins_check();v=a.ruins_view();
 ok(a.tick==6&&a.player.c.progress_q==30&&!a.player.c.catalysts,"study");
 ok(v["site"]["remaining"]==0&&v["history"].size()==2&&v["history"][1]["parent"]==v["history"][0]["id"],"study cause");
 reject(a,"RuinHarvest",{{"id",id}},"RUIN_SPENT");
 survey(b);b.action("RuinHarvest",{{"id",id}});b.ruins_check();
 ok(b.tick==4&&b.player.c.catalysts==2&&!b.player.c.progress_q,"harvest is alternate");
 b.action("Brew",J::object());ok(b.tick==6&&!b.player.c.catalysts&&b.market_view()["elixirs"]==1,"actual usable market input");
 reject(b,"RuinStudy",{{"id",id}},"RUIN_SPENT");
 Session c(101);survey(c);auto gate=asc::cult::threshold(c.player.c.realm);c.player.c.progress_q=gate-3;
 ok(c.ruins_view()["site"]["studyGain"]==3,"forecast capped");c.action("RuinStudy",{{"id",id}});
 ok(c.player.c.progress_q==gate&&c.player.c.realm==asc::cult::Realm::mortal&&c.player.c.successes==0,"cannot bypass breakthrough");
 Session d(101);survey(d);d.player.c.progress_q=gate;reject(d,"RuinStudy",{{"id",id}},"RUIN_GATE");
 ok(d.ruins_view()["enabled"]["harvest"]==true,"alternative despite growth cap");
 auto old=a.player.region;a.player.region=2;v=a.ruins_view();ok(!v["surveyed"].get<bool>()&&v["site"].is_null()&&v["history"].empty(),"hidden remote site");a.player.region=old;
 ok(a.ruins_view()["site"]["remaining"]==0,"reentry does not respawn");
}
void npc(){
 Session a(101),b(101);a.advance(24);a.ruins_check();auto rec=a.ruins.at("rows").at("1");auto who=rec.at("who").get<U>();
 ok(who>1&&a.byid.contains(who)&&a.journal.empty(),"autonomous actor");auto &person=a.people.at(a.byid.at(who));
 ok(rec["mode"]==1?person.c.progress_q>=rec["gain"].get<U>():person.c.catalysts>=2,"real NPC benefited");
 auto h=a.ruins_view().at("history");ok(h.size()==2&&h[1]["parent"]==h[0]["id"],"observer causal receipts without action");
 std::cout<<"seed 101: tick "<<a.tick<<" actor "<<who<<" mode "<<rec["mode"]<<" gain "<<rec["gain"]<<"\n";
 U id=survey(a);a.ruins_check();ok(a.ruins_view()["site"]["remaining"]==0,"prior local actor took cache");reject(a,"RuinStudy",{{"id",id}},"RUIN_SPENT");
 b.advance(23);b.advance(1);auto mirror=b.ruins;auto serial=b.serial;b.ruins_day();ok(b.ruins==mirror&&b.serial==serial,"idempotent dawn");
 survey(b);ok(a.hash()==b.hash(),"chunked replay");
 Session away(101);away.player.region=2;away.advance(24);away.player.region=1;auto out=away.ruins_view();ok(out.at("history").empty()&&out.at("site").is_null(),"remote claim was not witnessed");
 survey(away);out=away.ruins_view();ok(out.at("site").at("remaining")==0&&out.at("history").size()==1&&out.at("site").at("outcome").get<std::string>().find(std::to_string(who))==std::string::npos,"forensics not omniscient");
 Session m(101);m.ruinsEpoch=96;m.advance(96);ok(m.ruins.empty(),"no retrospective NPC resolution");m.advance(24);m.ruins_check();ok(m.ruins.at("dawn")==120,"prospective migration");
}
void malformed(){
 Session s(101);auto id=survey(s);s.action("RuinHarvest",{{"id",id}});
 auto broken=[&](auto fn){auto orig=s.ruins;fn(s.ruins);try{s.ruins_check();throw std::runtime_error("accepted tamper");}catch(const Error& e){ok(std::string(e.what())=="SAVE_RUINS_INVARIANT","wrong error");}s.ruins=orig;};
 broken([](J& x){x["rows"]["1"]["gain"]=1;});broken([](J& x){x["rows"]["1"]["claim"]=0;});broken([](J& x){x["rows"]["1"]["witness"]=false;});broken([](J& x){x["rows"]["1"]["history"][1]["parent"]=0;});broken([](J& x){x["rows"]["1"]["extra"]=1;});broken([](J& x){x["dawn"]=-1;});
 s.ruins_check();
}
}
int main(){try{options();npc();malformed();std::cout<<checks<<" ruin checks passed\n";return 0;}catch(const std::exception& e){std::cerr<<"ruins: "<<e.what()<<"\n";return 1;}}
