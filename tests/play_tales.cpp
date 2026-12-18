#include "ascension/slice.hpp"
#include <iostream>
#include <stdexcept>
using asc::slice::Session;using asc::slice::J;using asc::slice::Error;using asc::U;
namespace {
unsigned n=0;
void check(bool b,const char* m){++n;if(!b)throw std::runtime_error(m);}
void bad(Session& s,const char* command,J p,const char* expected){
 auto before=s.hash();auto t=s.tick;auto rev=s.revision;
 try{s.action(command,p);throw std::runtime_error("unexpectedly admitted");}
 catch(const Error& e){check(std::string(e.what())==expected,e.what());}
 check(s.hash()==before&&s.revision==rev&&s.tick==t,"reject changed authority");
}
U seek(Session& s){s.action("TaleSeek",J::object());s.tales_check();return s.tales_view().at("active").at("id").get<U>();}
void player_path(){
 Session a(101),b(101);
 auto v=a.tales_view();check(v["enabled"]["seek"]==true&&v["active"].is_null()&&a.tales.empty(),"fresh reversible query");
 bad(a,"TaleSeek",J{{"force",true}},"BAD_PAYLOAD");bad(a,"TaleGuide",J{{"id",0}},"BAD_PAYLOAD");
 U id=seek(a);auto v1=a.tales_view();auto who=v1.at("active").at("witness").get<U>();auto& w=a.people.at(a.byid.at(who));
 check(a.tick==1&&v1.at("enabled").at("guide").get<bool>()&&v1.at("history").size()==2,"seek discovered a direct source");
 bad(a,"TaleSeek",J::object(),"TALE_ALREADY_HEARD");bad(a,"TaleGive",J{{"id",id}},"TALE_NO_HERB");
 bad(a,"TaleGuide",J{{"id",id+1}},"TALE_STALE");
 auto hp=a.terrain.first_pool(1,asc::map::Resource::herb);auto stock=a.terrain.pool(hp)->stock;
 a.action("TaleGuide",J{{"id",id}});a.tales_check();v=a.tales_view();
 check(a.tick==4&&a.terrain.pool(hp)->stock+1==stock&&a.player.c.catalysts==0&&w.c.catalysts==1,"guide transfers exactly one plant to named NPC");
 check(asc::agency::trust(w.social,1)>0&&v["active"].is_null()&&v.at("history").size()==3,"named witness remembers, no phantom active case");
 auto h=v.at("history");check(h[1]["parent"]==h[0]["id"]&&h[2]["parent"]==h[1]["id"],"real three-link causal chain");
 bad(a,"TaleGive",J{{"id",id}},"TALE_STALE");bad(a,"TaleSeek",J::object(),"TALE_QUIET");
 a.player.region=2;v=a.tales_view();check(v.at("active").is_null()&&v.at("history").empty(),"distant records not exposed");
 id=seek(b);b.action("Gather",J::object());auto before=b.terrain.pool(hp)->stock;b.action("TaleGive",J{{"id",id}});
 b.tales_check();check(b.tick==3&&!b.player.c.catalysts&&b.people.at(b.byid.at(who)).c.catalysts==1&&b.terrain.pool(hp)->stock==before,"gift debits personal inventory not pool");
 std::cout<<"seed=101 petitioner="<<who<<" guide 0->1 herb; trust="<<asc::agency::trust(w.social,1)<<"\n";
}
void idle(){
 Session a(101),b(101);a.advance(96);for(unsigned i=0;i<96;++i)b.advance(1);
 a.tales_check();b.tales_check();check(a.hash()==b.hash()&&a.journal.empty()&&a.player.c.catalysts==0,"autonomy independent of requests and chunking");
 auto v=a.tales_view();std::cout<<"unattended seed=101 history="<<v.at("history").dump()<<"\n";
 check(!v.at("history").empty()&&v.at("history").at(0).at("tick")==24,"first actual dawn petition");
 check(v.at("history").size()>=2&&v.at("history")[1]["parent"]==v.at("history")[0]["id"],"unattended causal closure");
 auto h=a.tales;auto serial=a.serial;a.tales_day();check(a.tales==h&&a.serial==serial,"same dawn idempotent");
 Session migrated(101);migrated.talesEpoch=100;migrated.advance(96);check(migrated.tales.empty(),"no retroactive simulation");migrated.advance(24);check(migrated.tales.at("dawn")==120,"first new dawn");
}
void fixtures(){
 Session a(101);for(auto& c:a.people)c.region=2;
 auto& w=a.people[0];auto& helper=a.people[1];for(auto* c:{&w,&helper}){
  c->region=1;c->genesisAgeHours=23*asc::cult::year;c->c.catalysts=0;c->due=480;
 }
 w.role=2;helper.role=1;helper.c.catalysts=3;a.tick=24;a.tales_day();a.tales_check();
 check(a.tales.at("cards").at("1").at("w")==w.id&&!a.tales_view()["active"].is_object(),"requires direct consultation to act");
 U id=a.tales.at("cards").at("1").at("id");bad(a,"TaleGive",J{{"id",id}},"TALE_NOT_HEARD");
 a.tick=48;a.tales_day();a.tales_check();
 check(helper.c.catalysts==2&&w.c.catalysts==1&&asc::agency::trust(w.social,helper.id)>0,"NPC actual equal-unit aid and relationship");
 auto v=a.tales_view();check(v.at("history").size()==2&&v["history"][1]["parent"]==id,"NPC chain has traceable local source");
 // Isolate withdrawal with no available helper. NPC can walk away. A closed
 // or stale case must never conjure the original person or transfer remote herbs.
 Session x(101);auto old=seek(x);auto who=x.tales_view()["active"]["witness"].get<U>();
 x.people[x.byid.at(who)].region=2;bad(x,"TaleGuide",J{{"id",old}},"TALE_GONE");check(x.tales_view()["active"].is_null(),"departed target hidden");
 x.tick=24;x.tales_day();x.tales_check();check(!x.tales.at("cards").contains("1"),"removed orphan case");
 Session no(101);for(auto& c:no.people)c.region=2;no.tick=24;no.tales_day();check(no.tales.at("cards").empty(),"empty village cannot manufacture witness");
 auto tamper=[&](auto edit){auto save=a.tales;edit(a.tales);try{a.tales_check();throw std::runtime_error("accepted broken tale state");}
 catch(const Error& e){check(std::string(e.what())=="SAVE_TALES_INVARIANT","invariant");}a.tales=save;};
 tamper([](J& j){j["history"][1]["parent"]=j["history"][1]["id"];});tamper([](J& j){j["next"]["1"]=-1;});tamper([](J& j){j["dawn"]=1;});
}
}
int main(){try{player_path();idle();fixtures();std::cout<<n<<" tale checks passed\n";return 0;}catch(const std::exception& e){std::cerr<<"tales: "<<e.what()<<"\n";return 1;}}
