// Bailu apothecaries. Authority lives only in Session; UI quotes are read-only.
// Source/sinks: founding stock & money, actual resident herbs, 2 herbs per dose,
// actual consumptions. A resident's herb income enters the local mutual-aid fund.
#include "ascension/slice.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <map>
namespace asc::slice {
namespace {
constexpr U cap=1'000'000'000, open_purse=24, relief=1500, wound_relief=24;
[[noreturn]] void bad(){throw Error("SAVE_MARKET_INVARIANT");}
U read_u(const J& x) {
 if(!x.is_number_integer()||(!x.is_number_unsigned()&&x.get<std::int64_t>()<0))bad();
 U v=x.get<U>();if(v>cap)bad();return v;
}
struct Shop {
 U till{},fund{},herb{},dose{},qh{},qd{};  // bid/ask quote moves once a day
 U boughtH{},boughtD{},soldH{},soldD{},paid{},earned{}; // player perspective
 U gathered{},brewed{},used{},wages{},fundSpent{},unmet{},lastPatient{};
};
struct Book {U purse{open_purse},doses{},brewed{},taken{};std::map<U,Shop> shops;};
Shop opened(U seed,U id){
 const U h=mix(seed^mix(id+0x125U));Shop s;
 s.till=56+h%17;s.fund=36+(h>>12)%13;
 s.herb=3+(h>>8)%4;s.dose=1+(h>>16)%2;s.qh=4;s.qd=12;return s;
}
U ask(const Shop& s,bool dose){return dose?s.qd:s.qh;}
U bid(const Shop& s,bool dose){const U a=ask(s,dose);return a-std::max<U>(1,a/5);}
U updated_quote(U base,U target,U stock,U last) {
 const U divisor=stock+1; // round half-up, then bound both level and daily motion
 const U targetPrice=std::clamp((base*(target+1)+divisor/2)/divisor,(base+1)/2,3*base);
 const U step=std::max<U>(1,last/4);
 return std::clamp(targetPrice,last-step,last+step);
}
J encode_shop(const Shop&s,U r){
 return J::array({r,s.till,s.fund,s.herb,s.dose,s.qh,s.qd,s.boughtH,s.boughtD,s.soldH,s.soldD,s.paid,s.earned,s.gathered,s.brewed,s.used,s.wages,s.fundSpent,s.unmet,s.lastPatient});
}
J encode(const Book&b){
 J rows=J::array();for(const auto&[id,s]:b.shops)rows.push_back(encode_shop(s,id));
 return {{"v",1},{"purse",b.purse},{"doses",b.doses},{"brewed",b.brewed},{"taken",b.taken},{"shops",std::move(rows)}};
}
Book decode(const Session& w) {
 Book b;const J& j=w.market;if(!j.is_object())bad();if(j.empty())return b;
 if(j.size()!=6||!j.contains("v")||read_u(j.at("v"))!=1||!j.contains("purse")||!j.contains("doses")||!j.contains("brewed")||!j.contains("taken")||!j.contains("shops"))bad();
 b.purse=read_u(j.at("purse"));b.doses=read_u(j.at("doses"));b.brewed=read_u(j.at("brewed"));b.taken=read_u(j.at("taken"));
 const auto& rows=j.at("shops");if(!rows.is_array()||rows.empty()||rows.size()>32)bad();
 U last=0,paid=0,earned=0,boughtD=0,soldD=0,trades=0;
 for(const auto&k:rows){
   if(!k.is_array()||k.size()!=20)bad();
   std::array<U,20>a{};
   for(size_t i=0;i<a.size();++i)a[i]=read_u(k.at(i));
   const U r=a[0];if(r<=last||r>32)bad();last=r;
   Shop s{a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9],a[10],a[11],a[12],a[13],a[14],a[15],a[16],a[17],a[18],a[19]};
   auto g=opened(w.seed,r);
   // Compare sums, never compute a candidate negative balance; bound inputs before arithmetic.
   if(s.qh<2||s.qh>12||s.qd<6||s.qd>36||
      g.till+s.paid+s.fundSpent!=s.till+s.earned+s.wages||
      g.fund+s.wages!=s.fund+s.fundSpent||
      g.herb+s.soldH+s.gathered!=s.herb+s.boughtH+2*s.brewed||
      g.dose+s.soldD+s.brewed!=s.dose+s.boughtD+s.used||
      s.paid<2*s.boughtH+6*s.boughtD||s.paid>12*s.boughtH+36*s.boughtD||
      s.earned<s.soldH+5*s.soldD||s.earned>10*s.soldH+29*s.soldD||
      s.wages<s.gathered||s.wages>10*s.gathered||s.fundSpent<6*s.used||s.fundSpent>36*s.used||
      s.gathered>w.tick/24||s.brewed>w.tick/24||s.used>w.tick/24||s.unmet>w.tick/24||
      (s.used==0)!=(s.lastPatient==0)||(s.lastPatient&&(s.lastPatient<=1||!w.byid.count(s.lastPatient))))bad();
   trades+=s.boughtH+s.boughtD+s.soldH+s.soldD;
   b.shops.emplace(r,s);paid+=s.paid;earned+=s.earned;boughtD+=s.boughtD;soldD+=s.soldD;
 }
 // A recipe may straddle the dawn callback, with at most two reserved hours.
 if(trades+2*b.brewed+b.taken>w.tick+2)bad();
 if(open_purse+earned+w.freight.value("fees",U{})!=b.purse+paid||b.brewed+boughtD!=b.doses+b.taken+soldD)bad();
 return b;
}
std::pair<U,U> income(const Book& b){U in=0,out=0;for(auto&[id,s]:b.shops){in+=s.earned;out+=s.paid;}return {in,out};}
bool indicated(const cult::Cultivator& c,U tick){return c.fatigue_bp!=0||c.injured_until>tick;}
void treat(cult::Cultivator& c,U tick){
 c.fatigue_bp-=std::min<unsigned>(c.fatigue_bp,static_cast<unsigned>(relief));
 if(c.injured_until>tick)c.injured_until-=std::min(wound_relief,c.injured_until-tick);
}
bool can_finish(const Session&w,U hours){
 return w.player.c.alive && w.player.c.expires>w.tick && w.player.c.expires-w.tick>hours &&
        w.tick<=cult::year*1024-hours && w.player.c.pending.cmd.kind==cult::Action::idle;
}
}
// Admission is internal to the atomic freight settlement; old v3 markets keep zero freight fees.
void market_credit_carrier(Session& w,U amount){
 auto b=decode(w);if(amount!=2||b.purse>cap-amount)throw Error("MARKET_LIMIT");
 b.shops.try_emplace(w.player.region,opened(w.seed,w.player.region));
 b.purse+=amount;w.market=encode(b);
}
void Session::market_check()const{(void)decode(*this);}
J Session::market_view()const {
 const auto b=decode(*this);const auto i=b.shops.find(player.region);const auto s=i==b.shops.end()?opened(seed,player.region):i->second;
 auto [earned,paid]=income(b);U herbs=player.c.catalysts;const bool turn=can_finish(*this,1);
 J quotes={{"herb",{{"buy",s.qh},{"sell",bid(s,false)}}},{"elixir",{{"buy",s.qd},{"sell",bid(s,true)}}}};
 J enabled={{"brew",herbs>=2&&can_finish(*this,2)},{"take",turn&&b.doses>0&&indicated(player.c,tick)},
   {"buyHerb",turn&&s.herb>0&&b.purse>=s.qh},{"sellHerb",turn&&herbs>0&&s.till>=bid(s,false)},
   {"buyElixir",turn&&s.dose>0&&b.purse>=s.qd},{"sellElixir",turn&&b.doses>0&&s.till>=bid(s,true)}};
 return {{"region",player.region},{"coins",b.purse},{"herbs",herbs},{"elixirs",b.doses},{"brewed",b.brewed},{"taken",b.taken},{"earned",earned},{"paid",paid},
   {"netSales",static_cast<std::int64_t>(earned)-static_cast<std::int64_t>(paid)},{"shopCoins",s.till},{"fundCoins",s.fund},{"stock",{{"herb",s.herb},{"elixir",s.dose}}},
   {"quotes",std::move(quotes)},{"npcGathered",s.gathered},{"npcBrewed",s.brewed},{"npcUsed",s.used},{"unmet",s.unmet},{"lastPatient",s.lastPatient},{"enabled",std::move(enabled)}};
}
void Session::market_action(const std::string& act,const J&p) {
 if(!p.is_object())throw Error("BAD_PAYLOAD");
 bool sell=false,dose=false;
 if(act=="Trade"){
   if(p.size()!=2||!p.contains("item")||!p.contains("side")||!p["item"].is_string()||!p["side"].is_string()||
      (p["item"]!="herb"&&p["item"]!="elixir")||(p["side"]!="buy"&&p["side"]!="sell"))throw Error("BAD_PAYLOAD");
   sell=p["side"]=="sell";dose=p["item"]=="elixir";
 }else if((act!="Brew"&&act!="TakeElixir")||!p.empty())throw Error("BAD_PAYLOAD");
 const U duration=act=="Brew"?2:1;
 if(!player.c.alive)throw Error("DEAD");
 if(!can_finish(*this,duration))throw Error("MARKET_TIME");
 // Validate entitlement and balances on a private book: rejected commands do not wake the economy.
 auto b=decode(*this);auto& s=b.shops.try_emplace(player.region,opened(seed,player.region)).first->second;
 U herbs=player.c.catalysts;bool medicine=false;std::string line;
 if(act=="Trade"){
   U& own=dose?b.doses:herbs;U& stock=dose?s.dose:s.herb;U price=sell?bid(s,dose):ask(s,dose);
   if(sell){
     if(!own)throw Error("MARKET_NO_ITEM");
     if(s.till<price)throw Error("MARKET_TILL_EMPTY");
     if(b.purse>cap-price||stock>=cap)throw Error("MARKET_LIMIT");
     --own;++stock;s.till-=price;b.purse+=price;s.earned+=price;++(dose?s.soldD:s.soldH);
   }else{
     if(!stock)throw Error("MARKET_NO_STOCK");
     if(b.purse<price)throw Error("MARKET_NO_COINS");
     if(own>=cap||s.till>cap-price)throw Error("MARKET_LIMIT");
     ++own;--stock;s.till+=price;b.purse-=price;s.paid+=price;++(dose?s.boughtD:s.boughtH);
   }
   line=std::string(sell?"售出":"购入")+(dose?"一剂清露散":"一株晨露草")+"，"+(sell?"收入":"支付")+std::to_string(price)+"枚灵钱。";
 }else if(act=="Brew"){
   if(herbs<2)throw Error("MARKET_NO_HERBS");
   if(b.doses>=cap||b.brewed>=cap)throw Error("MARKET_LIMIT");
   herbs-=2;++b.doses;++b.brewed;line="你将两株晨露草捣研、煎滤，收得一剂清露散。";
 }else{
   if(!b.doses)throw Error("MARKET_NO_ITEM");
   if(!indicated(player.c,tick))throw Error("MARKET_NO_NEED");
   --b.doses;++b.taken;medicine=true;line="你服下清露散，药力缓解疲劳与伤势。";
 }
 auto next=encode(b);market=std::move(next);player.c.catalysts=herbs;if(medicine)treat(player.c,tick);
 note(player.region,std::move(line));advance(duration);
}
void Session::market_day(){
 // A first-town apothecary is part of the world, not a side-effect of opening its UI.
 // Other markets join the daily circuit only upon their first transaction/production.
 auto b=decode(*this);
 b.shops.try_emplace(1,opened(seed,1));
 struct Residents{Citizen* patient{};Citizen* grower{};bool present{};U severity{};};
 std::array<Residents,33> local{};
 for(auto&a:people){
   if(!a.c.alive||a.c.expires<=tick||a.region<1||a.region>32||a.passage||!b.shops.count(a.region))continue;
   auto& slot=local[a.region];slot.present=true;
   if(a.c.pending.cmd.kind!=cult::Action::idle)continue; // never rewrite a committed cultivation outcome
   if(a.c.catalysts>1&&!slot.grower)slot.grower=&a; // retain one herb for the resident's own pursuit
   const U severity=(a.c.injured_until>tick?10001U:0U)+a.c.fatigue_bp;
   if(severity>=600&&severity>slot.severity){slot.severity=severity;slot.patient=&a;}
 }
 for(auto&[r,s]:b.shops){
   auto& loc=local[r];const U wage=bid(s,false);
   if(loc.grower&&s.herb<5&&s.till>=wage){
     --loc.grower->c.catalysts;++s.herb;++s.gathered;s.till-=wage;s.fund+=wage;s.wages+=wage;
   }
   if(loc.present&&s.dose<3&&s.herb>=2){s.herb-=2;++s.dose;++s.brewed;}
   if(loc.patient){
     if(s.dose&&s.fund>=s.qd){--s.dose;++s.used;s.fund-=s.qd;s.till+=s.qd;s.fundSpent+=s.qd;s.lastPatient=loc.patient->id;treat(loc.patient->c,tick);
       if(r==player.region)note(r,"乡医为修士"+std::to_string(s.lastPatient)+"调服清露散，公药金实付"+std::to_string(s.qd)+"枚灵钱。");
     }else ++s.unmet;
   }
   s.qh=updated_quote(4,5,s.herb,s.qh);s.qd=updated_quote(12,2,s.dose,s.qd);
 }
 market=encode(b);
}
} // namespace asc::slice
