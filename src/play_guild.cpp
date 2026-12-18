#include "ascension/slice.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <map>

namespace asc::slice {
namespace {
// The cooperative is distinct from a person's hereditary clan. Member ids are
// references to real existing actors; there is no second inventory for them.
constexpr U home=1, storeCap=12, seats=6, volunteerTarget=4, week=168, end=cult::year*1024;
struct Record {U donated{},claimed{},next{};};
struct Book {
  bool joined{}; Record me; std::map<U,Record> roster;
  U stock{},retiredIn{},retiredOut{},dawn{},anchor{};
  std::string last{"社规：自愿入退；每次捐一株；缺草时每七日可领一株，不足不发。"};
};
[[noreturn]] void corrupt(){throw Error("SAVE_GUILD_INVARIANT");}
U uintv(const J& v,U limit=end+week){
  if(!v.is_number_integer()||(!v.is_number_unsigned()&&v.get<std::int64_t>()<0))corrupt();
  U x=v.get<U>();if(x>limit)corrupt();return x;
}
void fields(const J& j,std::initializer_list<const char*> keys){
  if(!j.is_object()||j.size()!=keys.size())corrupt();
  for(auto k:keys)if(!j.contains(k))corrupt();
}
bool living(const Citizen& c,U tick){return c.c.alive&&c.c.expires>tick;}
bool present(const Citizen& c,U tick){return living(c,tick)&&c.region==home&&!c.passage;}
bool adult(const Citizen& c,U now){
  return c.bornTick<=now&&c.genesisAgeHours+now-c.bornTick>=12*cult::year;
}
std::string name(const Session& s,U id){
  static constexpr const char* names[]{"林","沈","谢","叶","陆","许","程","周"};
  return id==1?s.player_name:std::string(names[id%8])+"修士"+std::to_string(id);
}
Record get_record(const J& j,const Session& s){
  if(!j.is_array()||j.size()!=3)corrupt();
  Record r{uintv(j.at(0)),uintv(j.at(1)),uintv(j.at(2))};
  if((r.claimed==0)!=(r.next==0)||r.next>s.tick+week||
     (r.claimed&&(r.next<week||r.next-week<s.expansionEpoch||r.claimed>1+(r.next-week-s.expansionEpoch)/week)))corrupt();
  return r;
}
J record(const Record& r){return J::array({r.donated,r.claimed,r.next});}
std::pair<U,U> totals(const Book& b){
  U in=b.me.donated+b.retiredIn,out=b.me.claimed+b.retiredOut;
  for(const auto& [id,r]:b.roster){in+=r.donated;out+=r.claimed;}
  return {in,out};
}
Book read(const Session& s){
  Book b;const J& j=s.guild;if(!j.is_object())corrupt();if(j.empty())return b;
  fields(j,{"v","joined","me","roster","stock","retiredIn","retiredOut","dawn","anchor","last"});
  if(uintv(j.at("v"))!=1||!j.at("joined").is_boolean()||!j.at("last").is_string())corrupt();
  b.joined=j.at("joined").get<bool>();b.me=get_record(j.at("me"),s);b.stock=uintv(j.at("stock"),storeCap);
  b.retiredIn=uintv(j.at("retiredIn"));b.retiredOut=uintv(j.at("retiredOut"));b.dawn=uintv(j.at("dawn"),s.tick);
  b.anchor=uintv(j.at("anchor"),s.serial);b.last=j.at("last").get<std::string>();
  if(b.last.empty()||b.last.size()>768||b.dawn%24||(b.dawn&&b.dawn<=s.expansionEpoch))corrupt();
  const J& rows=j.at("roster");if(!rows.is_array()||rows.size()>seats-(b.joined?1:0))corrupt();
  U prev=1;
  for(const auto& row:rows){
    if(!row.is_array()||row.size()!=2)corrupt();
    U id=uintv(row.at(0),s.next_id);if(id<=prev||!s.byid.contains(id))corrupt();prev=id;
    b.roster.emplace(id,get_record(row.at(1),s));
  }
  const auto [in,out]=totals(b);
  U days=b.dawn?(b.dawn/24-s.expansionEpoch/24):0;
  if(s.tick<s.expansionEpoch||out+b.stock!=in||in-b.me.donated>days||out-b.me.claimed>days||
     b.me.donated+b.me.claimed>s.tick-s.expansionEpoch+1)corrupt();
  return b;
}
J write(const Book& b){
  auto rows=J::array();for(const auto& [id,r]:b.roster)rows.push_back(J::array({id,record(r)}));
  return {{"v",1},{"joined",b.joined},{"me",record(b.me)},{"roster",std::move(rows)},{"stock",b.stock},
    {"retiredIn",b.retiredIn},{"retiredOut",b.retiredOut},{"dawn",b.dawn},{"anchor",b.anchor},{"last",b.last}};
}
// Vacate the seats of deceased members, but never delete their historical
// transfers. Retirement and replacement happen only on a real command/dawn;
// read-only views use an ephemeral copy of the book.
void prune(const Session& s,Book& b){
  for(auto it=b.roster.begin();it!=b.roster.end();){
    if(living(s.people.at(s.byid.at(it->first)),s.tick)){++it;continue;}
    b.retiredIn+=it->second.donated;b.retiredOut+=it->second.claimed;it=b.roster.erase(it);
  }
  if(!living(s.player,s.tick))b.joined=false;
}
void recruit(const Session& s,Book& b){
  if(b.roster.size()>=volunteerTarget)return;
  std::array<U,5> applicants{};
  for(const auto& c:s.people){
    if(!present(c,s.tick)||!adult(c,s.tick)||c.role>=5||b.roster.contains(c.id))continue;
    if(c.role!=1&&c.role!=2&&!c.mind.personality.loyal)continue;
    auto& id=applicants[c.role];if(!id||c.id<id)id=c.id;
  }
  // Medicinal gatherers and cultivators have complementary goals. A shortage
  // of willing local adults leaves a vacancy; a roster is never fabricated.
  for(auto role:{1U,2U,0U,4U,3U})if(applicants[role]&&b.roster.size()<volunteerTarget)b.roster.emplace(applicants[role],Record{});
}
U steward(const Book& b){
  U winner{},best{};
  auto rank=[&](U id,const Record& r){
    if(r.donated&&(r.donated>best||(r.donated==best&&id<winner))){winner=id;best=r.donated;}
  };
  if(b.joined)rank(1,b.me);
  for(auto& [id,r]:b.roster)rank(id,r);
  return winner;
}
enum class Op:unsigned{join,leave,aid,claim};
constexpr const char* labels[]{"join","leave","aid","claim"};
struct Gate{const char* code;const char* why;};
Gate gate(const Session& s,const Book& b,Op op){
  if(!living(s.player,s.tick))return {"DEAD","已寿尽，只能旁观。"};
  if(s.tick<s.expansionEpoch||s.tick>=end||s.player.c.expires-s.tick<=1||s.player.c.pending.cmd.kind!=cult::Action::idle)
    return {"GUILD_TIME","需要一个完整的空闲时辰。"};
  if(s.combat.value("active",false))return {"BOUT_BUSY","请先结束切磋。"};
  if(op!=Op::leave&&s.player.region!=home)return {"GUILD_AWAY","需到第一境白露药镇，当面办理。"};
  if(op==Op::join){
    if(b.joined)return {"GUILD_ALREADY","已经在社。"};
    if(b.roster.size()>=seats)return {"GUILD_FULL","社内席位已满。"};
  }else if(!b.joined)return {"GUILD_NOT_MEMBER","先在白露药镇自愿入社。"};
  if(op==Op::aid){
    if(!s.player.c.catalysts)return {"GUILD_NO_HERB","随身无药草；可采药或到药铺购买。"};
    if(b.stock>=storeCap)return {"GUILD_STORE_FULL","社库已满，暂不收草。"};
  }
  if(op==Op::claim){
    if(s.player.c.catalysts)return {"GUILD_NOT_IN_NEED","只向随身没有药草的社员发放。"};
    if(s.tick<b.me.next)return {"GUILD_COOLDOWN","距上次领草不足七日，退社也不会重置。"};
    if(!b.stock)return {"GUILD_EMPTY","社库空了，须等有人捐草。"};
  }
  return {"",""};
}
void deposit(Book& b,Record& r,Citizen& c){
  --c.c.catalysts;++b.stock;++r.donated;
}
void grant(Book& b,Record& r,Citizen& c,U now){
  --b.stock;++c.c.catalysts;++r.claimed;r.next=now+week;
}
}
void Session::guild_check()const{(void)read(*this);}
J Session::guild_view()const{
  Book b=read(*this);prune(*this,b);const bool here=player.region==home&&living(player,tick);
  // Only a simulated dawn registers NPCs. Inspection never creates members.
  J members=J::array(),enabled=J::object(),reasons=J::object();
  auto item=[&](U id,const Record& r){members.push_back({{"id",id},{"name",name(*this,id)},{"contributed",r.donated},{"claimed",r.claimed}});};
  if(here){if(b.joined)item(1,b.me);for(const auto& [id,r]:b.roster)item(id,r);}
  for(unsigned i=0;i<4;++i){auto g=gate(*this,b,Op(i));enabled[labels[i]]=!*g.code;reasons[labels[i]]=g.why;}
  const auto [in,out]=totals(b);
  auto known=[here](U n){return here?J(n):J(nullptr);};
  return {{"name","白露济草社"},{"region",home},{"here",here},{"member",b.joined},{"stock",known(b.stock)},{"capacity",storeCap},
     {"seats",seats},{"steward",known(steward(b))},{"members",std::move(members)},{"donated",known(in)},{"claimed",known(out)},
     {"playerDonated",b.me.donated},{"playerClaimed",b.me.claimed},{"nextClaimTick",b.me.next},
     {"enabled",std::move(enabled)},{"reasons",std::move(reasons)},{"lastEvent",here?b.last:"到白露药镇可查阅社簿。"}};
}
void Session::guild_action(const std::string& cmd,const J& payload){
  if(!payload.is_object()||!payload.empty())throw Error("BAD_PAYLOAD");
  Op op;if(cmd=="GuildJoin")op=Op::join;else if(cmd=="GuildLeave")op=Op::leave;else if(cmd=="GuildAid")op=Op::aid;
  else if(cmd=="GuildClaim")op=Op::claim;else throw Error("UNKNOWN_ACTION");
  Book b=read(*this);prune(*this,b);
  auto g=gate(*this,b,op);if(*g.code)throw Error(g.code);
  std::string line;
  switch(op){
   case Op::join:b.joined=true;line="你在白露济草社签下名册。可共济药草，也可随时退社。";break;
   case Op::leave:b.joined=false;line="你退出白露济草社，归还席位。已捐药草留在社库，领草间隔照旧。";break;
   case Op::aid:deposit(b,b.me,player);line="你从行囊捐出一株晨露草，记入济草社公库。";break;
   case Op::claim:grant(b,b.me,player,tick);line="济草社拨给你一株晨露草，计入行囊；下次须间隔七日。";break;
  }
  note(player.region,line,b.anchor);b.last=line;b.anchor=serial;
  if(op==Op::aid||op==Op::claim)for(const auto& [id,r]:b.roster){
    auto& witness=people.at(byid.at(id));if(present(witness,tick)){imprint(player,witness,serial);break;}
  }
  guild=write(b);advance(1);
}
void Session::guild_day(){
  if(tick%24||tick<=expansionEpoch)return;
  Book b=read(*this);if(b.dawn==tick)return;
  prune(*this,b);auto oldCount=b.roster.size();recruit(*this,b);
  auto entry=[&](const std::string& line){note(home,line,b.anchor);b.last=line;b.anchor=serial;};
  if(b.roster.size()>oldCount)entry("白露本地志愿修士补入济草社名册。药师值日，缺材者依社规领药。");
  b.dawn=tick;
  Citizen* helper=nullptr;Citizen* grower=nullptr;Citizen* beneficiary=nullptr;
  for(const auto& [id,r]:b.roster){
    auto& c=people.at(byid.at(id));if(!present(c,tick))continue;
    bool idle=c.c.pending.cmd.kind==cult::Action::idle;
    if(idle&&c.c.catalysts>1&&!helper)helper=&c;
    if(idle&&c.role==1&&c.c.catalysts<std::numeric_limits<U>::max()&&!grower)grower=&c;
    // A genuine cultivation goal, no material in hand, and same seven-day rule.
    if((c.role==2||c.c.progress_q)&&c.c.catalysts==0&&tick>=r.next&&c.c.pending.cmd.kind!=cult::Action::breakthrough
       &&(!beneficiary||c.c.progress_q>beneficiary->c.progress_q))beneficiary=&c;
  }
  if(b.stock<storeCap){
    bool picked=false;
    if(!helper&&grower&&harvest(*grower)){helper=grower;picked=true;}
    if(helper){
      deposit(b,b.roster.at(helper->id),*helper);
      entry(name(*this,helper->id)+(picked?"值日入圃采了一株晨露草，实收入社库。":"取随身余草一株捐入社库，仍留有自用药引。"));
    }
  }
  if(beneficiary&&beneficiary!=helper&&b.stock){
    grant(b,b.roster.at(beneficiary->id),*beneficiary,tick);
    entry(name(*this,beneficiary->id)+"缺少药引，按社规从公库领取一株晨露草。");
    if(helper)imprint(*helper,*beneficiary,serial);
  }
  guild=write(b);
}
} // namespace asc::slice
