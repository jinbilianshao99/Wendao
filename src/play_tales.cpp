// Local petitions arise from a real cultivator's missing material, not a reward roll.
// Compact authoritative ledger: one case per region; at most one spontaneous
// nomination each week. All mutation happens on a command or a simulated dawn.
#include "ascension/slice.hpp"
#include <algorithm>
#include <array>
#include <limits>
namespace asc::slice {
namespace {
constexpr U day=24, week=168, window=96, limit=cult::year*1024;
constexpr size_t pages=16;
const J& empty_object(){static const J j=J::object();return j;}
const J& empty_array(){static const J j=J::array();return j;}
const J& member(const J& j,const char* k,const J& fallback){
 auto i=j.find(k);return i==j.end()?fallback:*i;
}
std::string npc(U id){static constexpr const char* family[]{"林","沈","谢","叶","陆","许","程","周"};return std::string(family[id%8])+"修士"+std::to_string(id);}
bool present(const Citizen& c,U r,U now){
 return c.region==r&&!c.passage&&c.c.alive&&c.c.expires>now&&c.bornTick<=now&&
        c.genesisAgeHours+now-c.bornTick>=12*cult::year;
}
bool willing(const Citizen& c,U r,U now){
 return present(c,r,now)&&c.c.pending.cmd.kind==cult::Action::idle&&c.c.catalysts==0&&
        (c.role==2||c.c.progress_q!=0)&&c.c.realm!=cult::Realm::soul;
}
const Citizen* petitioner(const Session& s,U r){
 const Citizen* best=nullptr;
 for(const auto& c:s.people)if(willing(c,r,s.tick)&&c.c.expires-s.tick>3&&c.due>s.tick+3&&
    std::none_of(member(s.tales,"cards",empty_object()).begin(),member(s.tales,"cards",empty_object()).end(),[&](const J& old){return old.at("w")==c.id;})&&
    (!best||c.c.progress_q>best->c.progress_q||(c.c.progress_q==best->c.progress_q&&c.id<best->id)))best=&c;
 return best;
}
const J* find_card(const Session& s,U r){
 auto& slots=member(s.tales,"cards",empty_object());auto i=slots.find(std::to_string(r));return i==slots.end()?nullptr:&*i;
}
const Citizen* named(const Session& s,const J& c){
 auto i=s.byid.find(c.at("w").get<U>());return i==s.byid.end()?nullptr:&s.people.at(i->second);
}
bool nearby(const Session& s,const J& c){const auto* n=named(s,c);return n&&present(*n,c.at("r").get<U>(),s.tick);}
std::string askline(U id){return npc(id)+"备修时清点行囊，缺一株晨露草作药引，于是在本地求助。";}
void init(J& t){if(t.empty())t={{"v",1},{"dawn",0},{"cards",J::object()},{"next",J::object()},{"history",J::array()}};}
void remember(Session& s,U r,const std::string& line,U id,U parent,U at){
 if(s.player.region!=r||!s.player.c.alive||s.player.c.expires<=s.tick)return;
 auto& h=s.tales.at("history");
 for(const auto& entry:h)if(entry.at("id")==id)return;
 // An earlier petition can first become known after newer entries.
 J row={{"id",id},{"parent",parent},{"tick",at},{"region",r},{"text",line}};
 auto it=std::find_if(h.begin(),h.end(),[&](const J& x){return x.at("id")>id;});
 h.insert(it,row);if(h.size()>pages)h.erase(h.begin());
}
U cooldown(const Session& s,U r){
 return member(s.tales,"next",empty_object()).value(std::to_string(r),U{});
}
bool available_time(const Session& s,U h){
 return s.tick>=s.talesEpoch&&s.tick<=limit-h&&s.player.c.alive&&s.player.c.expires>s.tick+h&&
        s.player.c.pending.cmd.kind==cult::Action::idle&&!s.combat.value("active",false);
}
struct Gate{const char* code;const char* why;};
enum Op {seek,give,guide};
constexpr const char* keys[]{"seek","give","guide"};
Gate gate(const Session& s,const J* c,Op op){
 U r=s.player.region,h=op==guide?3:1;
 if(!available_time(s,h))return {"TALE_TIME","须先结束切磋或当前行动，并留足时辰。"};
 if(!c){
  if(op!=seek)return {"TALE_NOT_HEARD","先在本地打听乡闻。"};
  if(cooldown(s,r)>s.tick)return {"TALE_QUIET","刚有人来应过这宗事。可去邻境探听，或等七日。"};
  if(!petitioner(s,r))return {"TALE_NO_WITNESS","眼下没有正在备修、空闲又缺药引的本地修士。"};
 }else{
  if(!nearby(s,*c))return {"TALE_GONE","求助人已不在现场；次日乡簿更新。"};
  auto& w=*named(s,*c);
  if(w.c.catalysts)return {"TALE_MET","求助人已经有了药引，待次日记入结果。"};
  if(c->at("end").get<U>()<s.tick+h)return {"TALE_ENDED","时辰不足，已来不及办理。"};
  if(op==seek&&c->at("heard").get<bool>())return {"TALE_ALREADY_HEARD","已听过此事，可施援，也可自行离开。"};
  if(op!=seek&&!c->at("heard").get<bool>())return {"TALE_NOT_HEARD","先当面问清原委。"};
  if(op==give&&!s.player.c.catalysts)return {"TALE_NO_HERB","随身没有晨露草；可以先采药，或引路。"};
  if(op==guide){
   if(w.c.pending.cmd.kind!=cult::Action::idle||w.c.expires<=s.tick+h||w.due<=s.tick+h)
    return {"TALE_BUSY","对方正忙，无法同行；仍可当面赠草。"};
   auto p=s.terrain.pool(s.terrain.first_pool(static_cast<map::Id>(r),map::Resource::herb));
   if(!p||!p->stock)return {"TALE_BARE","本地药圃没有可采的晨露草。"};
  }
 }
 return {"",""};
}
void close_card(Session& s,U r){
 std::string k=std::to_string(r);s.tales.at("cards").erase(k);s.tales.at("next")[k]=s.tick+week;
}
[[noreturn]] void invalid(){throw Error("SAVE_TALES_INVARIANT");}
U natural(const J& value,U max){
 if(!value.is_number_integer()||(!value.is_number_unsigned()&&value.get<std::int64_t>()<0))invalid();
 U n=value.get<U>();if(n>max)invalid();return n;
}
void shape(const J& j,std::initializer_list<const char*> keys){
 if(!j.is_object()||j.size()!=keys.size())invalid();
 for(auto k:keys)if(!j.contains(k))invalid();
}
U region_key(const std::string& s){for(U r=1;r<=32;++r)if(s==std::to_string(r))return r;invalid();}
J opened(U r,U who,U at,U id){return {{"r",r},{"w",who},{"at",at},{"end",at+window},{"id",id},{"heard",false},{"echo",0}};}
}
void Session::tales_check()const{
 if(!tales.is_object())invalid();
 if(tales.empty())return;
 shape(tales,{"v","dawn","cards","next","history"});
 if(natural(tales.at("v"),1)!=1||tick<talesEpoch)invalid();
 auto dawn=natural(tales.at("dawn"),tick);if(dawn&&(dawn<=talesEpoch||dawn%day))invalid();
 for(auto k:{"cards","next"})if(!tales.at(k).is_object()||tales.at(k).size()>32)invalid();
 std::set<U> ids,who;
 for(auto& [k,c]:tales.at("cards").items()){
  shape(c,{"r","w","at","end","id","heard","echo"});
  U r=region_key(k),w=natural(c.at("w"),next_id),at=natural(c.at("at"),tick),id=natural(c.at("id"),serial),echo=natural(c.at("echo"),serial);
  if(natural(c.at("r"),32)!=r||at<talesEpoch||natural(c.at("end"),limit+window)!=at+window||
    !id||!ids.insert(id).second||!who.insert(w).second||!byid.contains(w)||!c.at("heard").is_boolean()||
    (c.at("heard").get<bool>()!=(echo!=0))||(echo&&echo<=id)||tales.at("next").contains(k))invalid();
 }
 for(auto& [k,v]:tales.at("next").items()){(void)region_key(k);auto n=natural(v,tick+week);if(n<talesEpoch+week)invalid();}
 auto& h=tales.at("history");if(!h.is_array()||h.size()>pages)invalid();U prev=0,when=0;
 for(auto& e:h){
  shape(e,{"id","parent","tick","region","text"});
  auto id=natural(e.at("id"),serial),at=natural(e.at("tick"),tick),r=natural(e.at("region"),32);
  if(id<=prev||at<when||at<talesEpoch||!r||natural(e.at("parent"),serial)>=id||
     !e.at("text").is_string()||e.at("text").get_ref<const std::string&>().empty()||e.at("text").get_ref<const std::string&>().size()>768)invalid();
  prev=id;when=at;
 }
}
J Session::tales_view()const{
 U r=player.region;auto c=find_card(*this,r);
 J active=nullptr,en=J::object(),why=J::object(),history=J::array();
 if(c&&c->at("heard").get<bool>()&&nearby(*this,*c)){
  U who=c->at("w");active={{"id",c->at("id")},{"title","山中求引"},{"witness",who},{"witnessName",npc(who)},
   {"detail",askline(who)+"你可以赠出行囊中的一株，也可以花三个时辰领他去本地药圃；离开不受罚。"},
   {"opened",c->at("at")},{"deadline",c->at("end")}};
 }
 for(auto op:{seek,give,guide}){auto g=gate(*this,c,op);en[keys[op]]=!*g.code;why[keys[op]]=g.why;}
 for(auto& e:member(tales,"history",empty_array()))if(e.at("region")==r)history.push_back(e);
 return {{"region",r},{"active",std::move(active)},{"enabled",std::move(en)},{"reasons",std::move(why)},{"history",std::move(history)}};
}
void Session::tales_action(const std::string& act,const J& payload){
 Op op;if(act=="TaleSeek")op=seek;else if(act=="TaleGive")op=give;else if(act=="TaleGuide")op=guide;else throw Error("UNKNOWN_ACTION");
 if(!payload.is_object()||(op==seek?!payload.empty():payload.size()!=1||!payload.contains("id")||
    !payload.at("id").is_number_integer()||payload.at("id")<=0))throw Error("BAD_PAYLOAD");
 U r=player.region;auto c=find_card(*this,r);
 if(op!=seek&&(!c||payload.at("id")!=c->at("id")))throw Error("TALE_STALE");
 auto g=gate(*this,c,op);if(*g.code)throw Error(g.code);
 auto key=std::to_string(r);init(tales);
 if(op==seek){
  if(!c){auto w=petitioner(*this,r);auto line=askline(w->id);note(r,line);
   tales.at("next").erase(key);tales.at("cards")[key]=opened(r,w->id,tick,serial);}
  auto& card=tales.at("cards").at(key);U id=card.at("id"),w=card.at("w");
  remember(*this,r,askline(w),id,0,card.at("at").get<U>());
  auto line="你当面向"+npc(w)+"问清药引之事。";note(r,line,id);remember(*this,r,line,serial,id,tick);
  card["echo"]=serial;card["heard"]=true;advance(1);return;
 }
 auto& w=people.at(byid.at(c->at("w").get<U>()));U cause=c->at("echo");
 std::string line;
 if(op==give){--player.c.catalysts;++w.c.catalysts;line="你把行囊里一株晨露草赠给"+npc(w.id)+"。药引有了来处，对方记住了你。";}
 else{if(!harvest(w))throw Error("TALE_BARE");line="你引"+npc(w.id)+"走到本地药圃，认出晨露草；对方亲采了一株，记下这次相助。";}
 note(r,line,cause);remember(*this,r,line,serial,cause,tick);imprint(player,w,serial);close_card(*this,r);
 advance(op==guide?3:1);
}
void Session::tales_day(){
 if(tick%day||tick<=talesEpoch)return;
 init(tales);if(tales.at("dawn")==tick)return;tales["dawn"]=tick;
 // A particular case gets at least one day for a person to intervene.
 auto& cards=tales.at("cards");
 for(auto it=cards.begin();it!=cards.end();){
  const J& c=*it;U r=c.at("r"),id=c.at("id"),at=c.at("at"),w=c.at("w");
  auto& person=people.at(byid.at(w));std::string line;Citizen* helped=nullptr;
  if(!present(person,r,tick))line="求助人"+npc(w)+"已不在此地，原乡闻作结。";
  else if(person.c.catalysts)line=npc(w)+"的行囊已有药引，旧求助不再生效。";
  else if(tick>=c.at("end").get<U>())line=npc(w)+"等到约期已过，收回求助。";
  else if(tick-at>=day){
   Citizen* donor=nullptr;Citizen* finder=nullptr;
   for(auto& x:people)if(x.id!=w&&present(x,r,tick)&&x.c.pending.cmd.kind==cult::Action::idle){
    if(x.c.catalysts>1&&(!donor||agency::trust(x.social,w)>agency::trust(donor->social,w)||(agency::trust(x.social,w)==agency::trust(donor->social,w)&&x.id<donor->id)))donor=&x;
    if(x.role==1&&(!finder||x.id<finder->id))finder=&x;
   }
   if(donor){--donor->c.catalysts;++person.c.catalysts;helped=donor;line=npc(donor->id)+"把随身多出的一株草交给"+npc(w)+"作药引。";}
   else if(finder&&person.c.pending.cmd.kind==cult::Action::idle&&harvest(person)){
    helped=finder;line=npc(finder->id)+"带"+npc(w)+"寻到本地药圃；求助人亲手采到一株药引。";
   }
  }
  if(line.empty()){++it;continue;}
  U parent=c.value("echo",U{});if(!parent)parent=id;
  note(r,line,parent);remember(*this,r,line,serial,parent,tick);
  if(helped)imprint(*helped,person,serial);
  tales.at("next")[it.key()]=tick+week;it=cards.erase(it);
 }
 // Rotation, independent of player position; first dawn in 白露 then all regions.
 U d=tick/day-(talesEpoch/day+1);
 if(d%7==0){
   U r=1+(d/7)%32;
   if(!find_card(*this,r)&&cooldown(*this,r)<=tick){
    if(const auto* w=petitioner(*this,r)){
     // A named traveler with an unresolved petition elsewhere may not post twice.
     bool posted=false;for(auto& old:cards)posted|=old.at("w")==w->id;
     if(!posted){std::string line=askline(w->id);note(r,line);remember(*this,r,line,serial,0,tick);
      auto key=std::to_string(r);tales.at("next").erase(key);cards[key]=opened(r,w->id,tick,serial);}
    }
   }
 }
}
} // namespace asc::slice
