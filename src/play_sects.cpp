// Three local institutions: books track earned lessons, not an extra character wallet.
// Bulletin-board data is public; current store and personnel are shown only at the gate.
#include "ascension/slice.hpp"
#include <algorithm>
#include <array>
#include <set>
namespace asc::slice {
namespace {
constexpr U limit=1024*cult::year,capacity=16;
struct School{U home;const char *name,*rule,*material,*work,*lesson;U duty,train,gain;int fatigue;};
constexpr std::array<School,3> schools{{
 {1,"照芦山房","先辨百草，后调百脉。药房只收本地实采的药，不以灵钱代值。","药材","辨草入圃","药浴调息",2,3,12,-400},
 {6,"听炉院","以器验心，以劳抵课。有泉用水淬，无泉则支粮请匠风淬。","淬器","淬火轮值","负炉炼气",3,4,22,300},
 {16,"候汐观","高处听泉，低处备谷。修士先为往来行者备粮，方习观息。","行粮","校汐备粮","守潮静观",2,3,15,-200}
}};
struct Seat{U id{},credit{},services{};};
struct House {U work{},used{},npcWork{},npcUsed{},retired{},anchor{};std::array<Seat,2> seats{};std::string last{"宗库尚无收支。"};U stock()const{return work+npcWork-used-npcUsed-retired;}};
struct Book {U member{},dawn{};std::array<House,3> h;};
[[noreturn]] void invalid(){throw Error("SAVE_SECTS_INVARIANT");}
U num(const J& j,U max){if(!j.is_number_integer()||(!j.is_number_unsigned()&&j.get<int64_t>()<0))invalid();U n=j.get<U>();if(n>max)invalid();return n;}
void fields(const J&j,std::initializer_list<const char*> kk){if(!j.is_object()||kk.size()!=j.size())invalid();for(auto k:kk)if(!j.contains(k))invalid();}
Book read(const Session&s){
 Book b;const J&j=s.sects;if(!j.is_object())invalid();if(j.empty())return b;
 fields(j,{"v","member","dawn","houses"});if(num(j.at("v"),1)!=1||s.tick<s.sectsEpoch)invalid();b.member=num(j.at("member"),3);b.dawn=num(j.at("dawn"),s.tick);
 if(b.dawn&&(b.dawn%24||b.dawn<=s.sectsEpoch))invalid();
 auto& hs=j.at("houses");if(!hs.is_array()||hs.size()!=3)invalid();std::set<U> retained;
 U npcOps=0;
 for(size_t i=0;i<3;++i){const auto&raw=hs.at(i);auto&h=b.h[i];
  fields(raw,{"duty","train","npcDuty","npcTrain","retired","anchor","seats","last"});
  h.work=num(raw.at("duty"),limit);h.used=num(raw.at("train"),h.work);h.npcWork=num(raw.at("npcDuty"),limit);h.npcUsed=num(raw.at("npcTrain"),h.npcWork);h.retired=num(raw.at("retired"),h.npcWork-h.npcUsed);h.anchor=num(raw.at("anchor"),s.serial);
  if(h.stock()>capacity||h.work*schools[i].duty+h.used*schools[i].train>s.tick-s.sectsEpoch+schools[i].train||!raw.at("last").is_string()||raw.at("last").get_ref<const std::string&>().size()>512)invalid();
  h.last=raw.at("last");npcOps+=h.npcWork+h.npcUsed;
  const auto&a=raw.at("seats");if(!a.is_array()||a.size()!=2)invalid();U posts=0,held=0;
  for(unsigned k=0;k<2;++k){const auto&v=a.at(k);if(!v.is_array()||v.size()!=3)invalid();auto &m=h.seats[k];m.id=num(v.at(0),s.next_id);m.services=num(v.at(2),h.npcWork);m.credit=num(v.at(1),m.services);
   if((!m.id&&(m.credit||m.services))||(m.id&&(m.id==1||!s.byid.contains(m.id)||!retained.insert(m.id).second)))invalid();
   posts+=m.services;held+=m.credit;
  }if(posts>h.npcWork||held!=h.npcWork-h.npcUsed-h.retired)invalid();
 }
 if(npcOps>(b.dawn?b.dawn/24-s.sectsEpoch/24:0))invalid();
 return b;
}
J encode(const Book&b){J a=J::array();for(auto&h:b.h){J m=J::array();for(auto&e:h.seats)m.push_back({e.id,e.credit,e.services});a.push_back({{"duty",h.work},{"train",h.used},{"npcDuty",h.npcWork},{"npcTrain",h.npcUsed},{"retired",h.retired},{"anchor",h.anchor},{"seats",m},{"last",h.last}});}
 return {{"v",1},{"member",b.member},{"dawn",b.dawn},{"houses",a}};}
std::string actor(U id){static constexpr const char* n[]{"林","沈","谢","叶","陆","许","程","周"};return std::string(n[id%8])+"修士"+std::to_string(id);}
bool alive(const Citizen&a,U tick){return a.c.alive&&a.c.expires>tick;}
bool adult(const Citizen&a,U t){return a.bornTick<=t&&a.genesisAgeHours+t-a.bornTick>=12*cult::year;}
U gain(const Citizen&a,const School&d,U services){U cap=cult::threshold(a.c.realm);return a.c.progress_q>=cap?0:std::min<U>(cap-a.c.progress_q,d.gain+(services>=2?6:0));}
U train(Citizen&a,const School&d,U service){
 U g=gain(a,d,service);a.c.progress_q+=g;a.c.fatigue_bp=static_cast<unsigned>(std::clamp(static_cast<int>(a.c.fatigue_bp)+d.fatigue,0,10000));return g;
}
// Do not appropriate the last eight public rations. Forge dry-quenching is
// available on seeds whose actual region topology does not include a spring.
map::Id pool(const Session&s,size_t i){return i==2?0:s.terrain.first_pool(schools[i].home,i==0?map::Resource::herb:map::Resource::water);}
bool useGrain(const Session&s,size_t i){return i==2||(i==1&&!pool(s,i));}
bool supplies(const Session&s,size_t i){if(useGrain(s,i))return s.pantry[schools[i].home]>8;auto p=s.terrain.pool(pool(s,i));return p&&p->stock;}
void consume(Session&s,size_t i){
 if(!supplies(s,i))throw Error("SECT_RESOURCE");if(useGrain(s,i)){auto r=schools[i].home;--s.pantry[r];++s.food_used[r];}
 else if(!s.terrain.take(pool(s,i),1,s.tick).ok)throw Error("SECT_RESOURCE");
}
enum Op{join,leave,duty,lesson};
constexpr const char* keys[]={"join","leave","duty","train"};
struct Gate{const char*code,*why;};
Gate gate(const Session&s,const Book&b,size_t i,Op op){
 const auto&d=schools[i];auto&h=b.h[i];U duration=op==duty?d.duty:op==lesson?d.train:1;
 if(!alive(s.player,s.tick)||s.tick<s.sectsEpoch||s.tick>limit-duration||s.player.c.expires<=s.tick+duration||s.player.c.pending.cmd.kind!=cult::Action::idle||s.combat.value("active",false))return {"SECT_BUSY","须空出足够时辰，并先结束切磋。"};
 if(op!=leave&&s.player.region!=d.home)return {"SECT_AWAY","请到山门当面办理。"};
 if(op==join){if(b.member)return {"SECT_ENROLLED","已有师承；如要改投，请先退出原宗。"};}
 else if(b.member!=i+1)return {"SECT_NOT_MEMBER","尚未加入此门。"};
 if(op==duty){if(h.stock()>=capacity)return {"SECT_FULL","宗库已满，须先消耗资材。"};
  if(!supplies(s,i))return {"SECT_RESOURCE","本地资材不足，须等补给；口粮须留八份保底。"};}
 if(op==lesson){
  if(h.work==h.used)return {"SECT_MERIT","须先值役，取得本门一张功帖。"};
  if(!h.stock())return {"SECT_EMPTY","本门宗库没有资材。"};
  if(!gain(s.player,d,h.work))return {"SECT_GATE","修为已临瓶颈，须先尝试突破。"};
  if(d.fatigue>0&&s.player.c.fatigue_bp>9700)return {"SECT_TIRED","负炉过重，须先休息。"};
 }return {"",""};
}
}
void Session::sects_check()const{(void)read(*this);}
J Session::sects_view()const{
 Book b=read(*this);J rows=J::array();U local=0;
 for(size_t i=0;i<3;++i){auto&d=schools[i];auto&h=b.h[i];bool here=player.region==d.home&&alive(player,tick);if(here)local=i+1;
  J en=J::object(),why=J::object(),steward=nullptr,roster=J::array();
  for(auto op:{join,leave,duty,lesson}){auto g=gate(*this,b,i,op);en[keys[op]]=!g.code[0];why[keys[op]]=g.why;}
  if(here)for(auto&m:h.seats){if(!m.id||!alive(people[byid.at(m.id)],tick))continue;
   auto n=actor(m.id);if(steward.is_null())steward=n;roster.push_back({{"id",m.id},{"name",n},{"merit",m.credit},{"atHome",people[byid.at(m.id)].region==d.home&&!people[byid.at(m.id)].passage}});
  }
  auto localOnly=[here](U n){return here?J(n):J(nullptr);};
  std::string source= i==0?"本地药圃一株草":useGrain(*this,i)?"本地公仓一份粮":"本地泉水一份";
  std::string q="值役耗"+std::to_string(d.duty)+"时、"+source+"，得一张功帖；修习耗"+std::to_string(d.train)+"时、一张功帖与一份"+d.material+"，本阶可增"+std::to_string(gain(player,d,h.work))+"修为，疲劳"+(d.fatigue>0?"+":"")+std::to_string(d.fatigue)+"（万分制）。";
  rows.push_back({{"id",i+1},{"region",d.home},{"name",d.name},{"doctrine",d.rule},{"material",d.material},{"dutyName",d.work},{"trainName",d.lesson},{"dutyHours",d.duty},{"trainHours",d.train},{"here",here},{"member",b.member==i+1},{"rank",b.member!=i+1?"未入门":h.work>=2?"入室弟子":"记名弟子"},{"merit",h.work-h.used},{"duties",h.work},{"trained",h.used},{"stock",localOnly(h.stock())},{"capacity",capacity},{"npcDuties",localOnly(h.npcWork)},{"npcTrained",localOnly(h.npcUsed)},{"funeralUse",localOnly(h.retired)},{"steward",steward},{"roster",roster},{"last",here?J(h.last):J(nullptr)},{"quote",q},{"enabled",en},{"reasons",why}});
 }return {{"member",b.member},{"local",local},{"schools",std::move(rows)}};
}
void Session::sects_action(const std::string&cmd,const J&p){
 Op op;if(cmd=="SectJoin")op=join;else if(cmd=="SectLeave")op=leave;else if(cmd=="SectDuty")op=duty;else if(cmd=="SectTrain")op=lesson;else throw Error("UNKNOWN_ACTION");
 if(!p.is_object()||p.size()!=1||!p.contains("id")||!p["id"].is_number_integer()||p["id"]<1||p["id"]>3)throw Error("BAD_PAYLOAD");
 size_t i=p["id"].get<size_t>()-1;auto b=read(*this);auto g=gate(*this,b,i,op);if(g.code[0])throw Error(g.code);
 const auto&d=schools[i];auto&h=b.h[i];U time=1;std::string message;
 if(op==join){b.member=i+1;message=std::string("你拜入")+d.name+"，堂簿沿用，没有入门赠礼。";}
 else if(op==leave){b.member=0;message=std::string("你辞别")+d.name+"恢复散修身份，原门功帖留账，不可跨门支用。";}
 else if(op==duty){consume(*this,i);++h.work;time=d.duty;message="你"+std::string(d.work)+"，宗库实收一份"+d.material+"，记功帖一张。";if(h.work==2)message+="两次值役验毕，晋为入室弟子。";}
 else{U g0=train(player,d,h.work);++h.used;time=d.train;message="你交回一张功帖，领用一份"+std::string(d.material)+"，"+d.lesson+"，修为增加"+std::to_string(g0)+"。";}
 // A remote resignation cannot expose a distant event's cause or text.
 note(player.region,message,player.region==d.home?h.anchor:0);if(player.region==d.home){h.anchor=serial;h.last=message;}
 sects=encode(b);advance(time);
}
void Session::sects_day(){
 if(tick<=sectsEpoch||tick%24)return;Book b=read(*this);if(b.dawn==tick)return;b.dawn=tick;
 size_t i=(tick/24-1-sectsEpoch/24)%3;const auto&d=schools[i];auto&h=b.h[i];std::set<U> taken;
 for(size_t k=0;k<b.h.size();++k)for(auto&m:b.h[k].seats){auto& house=b.h[k];
  if(m.id&&!alive(people.at(byid.at(m.id)),tick)){
   if(m.credit){auto text=actor(m.id)+"寿尽；以未用功帖结清"+std::to_string(m.credit)+"份"+schools[k].material+"，随葬致祭。";
    house.retired+=m.credit;note(schools[k].home,text,house.anchor);house.anchor=serial;house.last=text;}
   m={};
  }if(m.id)taken.insert(m.id);
 }
 // Reports, not omniscient global recruitment. Only adults physically at the gate
 // may enroll. Members keep their school when traveling; a vacancy stays empty.
 for(auto&m:h.seats){if(m.id)continue;const Citizen* best=nullptr;
  for(auto&c:people){if(c.region!=d.home||c.passage||!alive(c,tick)||!adult(c,tick)||taken.contains(c.id))continue;
   auto pref=[i](const Citizen&a){return a.role==std::array<unsigned,3>{1,4,0}[i]?2u:a.mind.personality.loyal?1u:0u;};
   if(!best||pref(c)>pref(*best)||(pref(c)==pref(*best)&&c.id<best->id))best=&c;}
  if(best){m.id=best->id;taken.insert(m.id);}
 }
 // Alternate who takes today's half-shift; at most one operation per dawn.
 for(unsigned k=0;k<2;++k){auto&m=h.seats[(k+(tick/24-1)/3)%2];if(!m.id)continue;auto idx=byid.at(m.id);auto&a=people[idx];
  if(a.region!=d.home||a.passage||!alive(a,tick)||a.c.pending.cmd.kind!=cult::Action::idle||a.due<=tick||a.c.expires<=a.due+4)continue;
  bool study=m.credit&&h.stock()&&gain(a,d,m.services)&&(d.fatigue<=0||a.c.fatigue_bp<=9700);
  std::string t;U hrs;
  if(study){U g=train(a,d,m.services);++h.npcUsed;--m.credit;hrs=d.train;t=actor(a.id)+"领用宗材"+d.lesson+"，修为增加"+std::to_string(g)+"。";}
  // Two apprenticeship bins remain available for walk-in duties even if
  // both resident stewards are at their cultivation bottleneck.
  else if(h.stock()<capacity-2&&supplies(*this,i)){consume(*this,i);++h.npcWork;++m.credit;++m.services;hrs=d.duty;t=actor(a.id)+d.work+"，库中新增一份"+d.material+"。";}
  else continue;
  wake.erase({a.due,idx});a.due+=hrs;wake.emplace(a.due,idx);note(d.home,t,h.anchor);h.anchor=serial;h.last=t;break;
 }sects=encode(b);
}
} // namespace asc::slice
