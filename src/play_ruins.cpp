// One finite cache per eligible *existing* location; surveying is knowledge, not spawning.
// The herb roots and the pattern are one organism: cutting it or circulating its qi
// irrevocably disperses the other use. A settled cache never respawns or re-rolls.
#include "ascension/slice.hpp"
#include <algorithm>
#include <limits>
#include <set>

namespace asc::slice {
namespace {
constexpr U day=24, horizon=1024*cult::year, herbs=2, resonance=30;
enum Op { survey, study, cut };
constexpr const char* keys[]={"survey","study","harvest"};
constexpr U hours[]={2,4,2};
const map::Location* place(const Session& s,U region){
 const auto* r=s.terrain.region(static_cast<map::Id>(region));
 if(r) for(auto kind:{map::Place::ruin,map::Place::vein,map::Place::garden})
   for(auto id:r->locations){auto p=s.terrain.location(id);if(p->kind==kind)return p;}
 return nullptr;
}
std::string title(const map::Location& l){
 switch(l.kind){case map::Place::ruin:return "断碑根室";case map::Place::vein:return "灵脉石龛";default:return "旧圃石垄";}
}
std::string actor(U id){if(id==1)return "你";static constexpr const char* names[]{"林","沈","谢","叶","陆","许","程","周"};return std::string(names[id%8])+"修士"+std::to_string(id);}
U gain(const Citizen& a){auto cap=cult::threshold(a.c.realm);return cap>a.c.progress_q?std::min(resonance,cap-a.c.progress_q):0;}
const J* record(const Session& s,U r){if(s.ruins.empty())return nullptr;auto& rows=s.ruins.at("rows");auto it=rows.find(std::to_string(r));return it==rows.end()?nullptr:&*it;}
void init(Session& s){if(s.ruins.empty())s.ruins={{"v",1},{"dawn",0},{"rows",J::object()}};}
J& row(Session& s,U r){
 init(s);auto& a=s.ruins.at("rows")[std::to_string(r)];
 if(a.is_null())a={{"survey",0},{"source",0},{"claim",0},{"who",0},{"mode",0},{"gain",0},{"witness",false},{"history",J::array()}};
 return a;
}
bool used(const J* a){return a&&a->at("claim")!=0;}
bool known(const J* a){return a&&a->at("survey")!=0;}
bool watching(const Session& s,U r){return s.player.region==r&&s.player.c.alive&&s.player.c.expires>s.tick;}
void remember(const Session& s,J& a,U r,const std::string& t,U p){
 a.at("history").push_back({{"id",s.serial},{"tick",s.tick},{"parent",p},{"region",r},{"text",t}});
}
struct Gate{const char* code;const char* why;};
Gate gate(const Session& s,const J* row,const map::Location* l,Op op){
 if(s.tick<s.ruinsEpoch||s.tick>horizon-hours[op]||!s.player.c.alive||s.player.c.expires<=s.tick+hours[op]||
    s.combat.value("active",false)||s.player.c.pending.cmd.kind!=cult::Action::idle)
    return {"RUIN_BUSY","须先结束当前行动，并留足时辰。"};
 if(op==survey)return known(row)?Gate{"RUIN_SURVEYED","此境已经踏勘。换一境寻迹，不会重置旧迹。"}:Gate{"",""};
 if(!known(row))return {"RUIN_UNKNOWN","未探明此境，先花两个时辰踏勘。"};
 if(!l)return {"RUIN_EMPTY","此境无可辨认的遗迹，可前往他境。"};
 if(used(row))return {"RUIN_SPENT","灵纹已经散尽，同一处不能再取。"};
 if(op==study&&!gain(s.player))return {"RUIN_GATE","已达此境瓶颈，继续参悟不会增益；仍可采药。"};
 if(op==cut&&s.player.c.catalysts>std::numeric_limits<U>::max()-herbs)return {"RUIN_CAP","行囊已满。"};
 return {"",""};
}
std::string settle(Citizen& a,Op op,J& rec){
 U amount;
 if(op==study){amount=gain(a);a.c.progress_q+=amount;}
 else{amount=herbs;a.c.catalysts+=amount;}
 rec["who"]=a.id;rec["mode"]=static_cast<U>(op);rec["gain"]=amount;
 return actor(a.id)+(op==study?"依照根纹调息，修为增加"+std::to_string(amount)+"；纹光随即散尽。":"采下两株晨露草，收入行囊；根纹随采收而散。");
}
[[noreturn]] void bad(){throw Error("SAVE_RUINS_INVARIANT");}
U natural(const J& x,U max){
 if(!x.is_number_integer()||(!x.is_number_unsigned()&&x.get<std::int64_t>()<0))bad();
 U n=x.get<U>();if(n>max)bad();return n;
}
void shape(const J& j,std::initializer_list<const char*> keys){
 if(!j.is_object()||j.size()!=keys.size())bad();for(auto k:keys)if(!j.contains(k))bad();
}
}
J Session::ruins_view()const{
 auto r=player.region;const auto* l=place(*this,r);const J* a=record(*this,r);J site=nullptr,en=J::object(),why=J::object();
 if(known(a)&&l){
  std::string outcome;if(used(a))outcome=a->at("witness").get<bool>()?actor(a->at("who").get<U>())+(a->at("mode")==study?"已参悟根纹。":"已取走灵草。"):"只见散尽的纹痕，不知是谁先到。";
  site={{"id",l->id},{"name",title(*l)},{"remaining",used(a)?0:1},{"capacity",1},{"studyGain",used(a)?0:gain(player)},{"harvestGain",used(a)?0:herbs},{"outcome",outcome}};
 }
 for(auto op:{survey,study,cut}){auto g=gate(*this,a,l,op);en[keys[op]]=!g.code[0];why[keys[op]]=g.why;}
 return {{"region",r},{"surveyed",known(a)},{"site",std::move(site)},{"enabled",std::move(en)},{"reasons",std::move(why)},{"history",a?a->at("history"):J::array()}};
}
void Session::ruins_action(const std::string& cmd,const J& p){
 Op op;if(cmd=="RuinSurvey")op=survey;else if(cmd=="RuinStudy")op=study;else if(cmd=="RuinHarvest")op=cut;else throw Error("UNKNOWN_ACTION");
 if(!p.is_object()||(op==survey?!p.empty():p.size()!=1||!p.contains("id")||!p.at("id").is_number_integer()||p.at("id")<=0))throw Error("BAD_PAYLOAD");
 const auto r=player.region;const auto* l=place(*this,r);auto old=record(*this,r);
 auto g=gate(*this,old,l,op);if(g.code[0])throw Error(g.code);
 if(op!=survey&&p.at("id")!=l->id)throw Error("RUIN_STALE");
 auto& a=row(*this,r);
 if(op==survey){
  std::string t;
  if(!l)t="你踏勘此境，没有寻到藏有根纹的遗址。";
  else if(used(&a))t="你在"+title(*l)+"辨出散尽的旧纹；此处机缘已被人取用。";
  else t="你沿地势踏勘"+title(*l)+"，找到两株同根晨露草：参悟则耗其气，采收则断其纹。";
  U parent=used(&a)&&a.at("witness").get<bool>()?a.at("claim").get<U>():0;
  note(r,t,parent);a["survey"]=serial;remember(*this,a,r,t,parent);
 }else{
  U pId=a.at("survey");auto line=settle(player,op,a);note(r,line,pId);
  a["source"]=pId;a["claim"]=serial;a["witness"]=true;remember(*this,a,r,line,pId);
 }
 advance(hours[op]);
}
void Session::ruins_day(){
 if(tick<=ruinsEpoch||tick%day)return;
 init(*this);if(ruins.at("dawn")==tick)return;ruins["dawn"]=tick;
 U r=1+(tick/day-1-ruinsEpoch/day)%32;auto l=place(*this,r);
 if(!l||used(record(*this,r)))return;
 // One local candidate per dawn. Match a real adult with an idle cultivation slot;
 // leave existing journeys, attempts, and petitioners undisturbed.
 size_t pick=people.size();U best=0;Op op=cut;
 for(size_t i=0;i<people.size();++i){const auto& a=people[i];
  if(a.region!=r||a.passage||!a.c.alive||a.bornTick>tick||a.genesisAgeHours+tick-a.bornTick<12*cult::year||
     a.c.pending.cmd.kind!=cult::Action::idle||a.due<=tick||a.due+6>=a.c.expires)continue;
  if(!tales.empty()){auto c=tales.at("cards").find(std::to_string(r));if(c!=tales.at("cards").end()&&c->at("w")==a.id)continue;}
  Op want=a.role==2&&gain(a)?study:cut;if(want==cut&&a.c.catalysts>std::numeric_limits<U>::max()-herbs)continue;
  U score=want==study?4:(a.role==1?3:!a.c.catalysts?2:1);
  if(score>best||(score==best&&a.id<people[pick].id)){best=score;pick=i;op=want;}
 }
 if(pick==people.size())return;
 auto& person=people[pick];auto& a=row(*this,r);bool seen=watching(*this,r);
 auto search=seen?actor(person.id)+"踏勘"+title(*l)+"，发现同根灵草。":"地上留下了踏勘遗迹的足印。";
 note(r,search);U cause=serial;if(seen)remember(*this,a,r,search,0);
 auto result=settle(person,op,a);if(!seen)result="遗址的根纹散尽，只留下旧痕。";
 note(r,result,cause);if(seen)remember(*this,a,r,result,cause);
 a["source"]=cause;a["claim"]=serial;a["witness"]=seen;
 // Charge both surveying and settlement by postponing the actor's existing next
 // decision; outstanding actions are excluded, expiry is not postponed.
 wake.erase({person.due,pick});person.due+=hours[survey]+hours[op];wake.emplace(person.due,pick);
}
void Session::ruins_check()const{
 if(!ruins.is_object())bad();if(ruins.empty())return;
 shape(ruins,{"v","dawn","rows"});if(natural(ruins.at("v"),1)!=1||tick<ruinsEpoch)bad();
 U d=natural(ruins.at("dawn"),tick);if(d&&(d%day||d<=ruinsEpoch))bad();
 auto& rows=ruins.at("rows");if(!rows.is_object()||rows.size()>32)bad();
 std::set<U> events;
 for(auto& [key,a]:rows.items()){
  U r=1;for(;r<=32&&key!=std::to_string(r);++r){}if(r>32)bad();
  shape(a,{"survey","source","claim","who","mode","gain","witness","history"});
  U s=natural(a.at("survey"),serial),src=natural(a.at("source"),serial),cl=natural(a.at("claim"),serial);
  U who=natural(a.at("who"),next_id),mode=natural(a.at("mode"),cut),v=natural(a.at("gain"),resonance);
  if(!a.at("witness").is_boolean()||(!s&&!cl))bad();const bool seen=a.at("witness");
  if(s&&!events.insert(s).second)bad();
  if(cl){
   if(!place(*this,r)||!src||src>=cl||!events.insert(cl).second||!who||(!byid.contains(who)&&who!=1)||
      !mode||!v||(mode==cut&&v!=herbs)||(who==1&&(!seen||!s||s!=src))||
      (who!=1&&(!d||!events.insert(src).second)))bad();
  }else if(src||who||mode||v||seen)bad();
  auto& h=a.at("history");if(!h.is_array()||h.size()!=(s?1u:0u)+(seen?(who==1?1u:2u):0u))bad();
  U id=0;std::set<U> known;
  for(auto& e:h){shape(e,{"id","parent","region","tick","text"});
   U at=natural(e.at("tick"),tick),n=natural(e.at("id"),serial),parent=natural(e.at("parent"),serial);
   if(!n||n<=id||(n!=s&&n!=src&&n!=cl)||natural(e.at("region"),32)!=r||at<ruinsEpoch||parent>=n||
      (parent&&!known.contains(parent))||(n==cl&&parent!=src)||!e.at("text").is_string()||e.at("text").get_ref<const std::string&>().empty()||e.at("text").get_ref<const std::string&>().size()>500)bad();
   known.insert(n);id=n;
  }
 }
}
} // namespace asc::slice
