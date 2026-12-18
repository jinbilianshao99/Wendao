// Two co-operative stations share a finite, two-way supply line. No world-clock
// seed, remote quotes, mystery buyer, negative purse, or cargo reset on arrival.
#include "ascension/slice.hpp"
#include <algorithm>
#include <limits>
namespace asc::slice {
void market_credit_carrier(Session&,U);  // credited against freight.fees in the same command
namespace {
constexpr U C=1'000'000'000, capital=32, price=6, fee=2, week=7*24;
[[noreturn]] void bad(){throw Error("SAVE_FREIGHT_INVARIANT");}
struct Order {bool player{},sand{};U start{},deadline{},arrive{},carrier{};};
struct Farm {
 U homeCoins{capital},otherCoins{capital},homeSand{2},otherSand{},homeTools{},otherTools{},npcCharges{};
 U produced{},crafted{},fitted{},used{},sandLots{},toolLots{},paidSand{},paidTools{},cancelled{},npcReturned{},shortage{};
 U sand{},charges{},condensed{},forged{},sifted{},fees{};
 std::optional<Order> order;
 std::string last{"白露灵脉的两份开业灵砂已入库，等人沿驿路送往制器工坊。"};
};
const map::Route& road(const Session&w){return *w.terrain.route(w.terrain.region(1)->routes.front());}
U other(const Session&w){const auto&e=road(w);return e.a==1?e.b:e.a;}
U eta(const Session&w){const auto&e=road(w);return U(e.hours)*(e.status==map::Status::slow?2:1)+e.transfer;}
U target(const Session&w,bool sand){return sand?other(w):1;}
U source(const Session&w,bool sand){return sand?1:other(w);}
const char* item(bool sand){return sand?"sand":"sieve";}
const char* label(bool sand){return sand?"灵砂":"采药灵筛";}
U qty(bool sand){return sand?2:1;}
U available(const Session&w,map::Resource k,U r){const auto*p=w.terrain.pool(w.terrain.first_pool(static_cast<map::Id>(r),k));return p?p->stock:0;}
bool free_for(const Session&w,U h){return w.player.c.alive&&w.player.c.expires>w.tick&&w.player.c.expires-w.tick>h&&w.tick<=cult::year*1024-h&&w.player.c.pending.cmd.kind==cult::Action::idle;}
U n(const J&v){if(!v.is_number_integer()||(!v.is_number_unsigned()&&v.get<std::int64_t>()<0))bad();auto z=v.get<U>();if(z>C)bad();return z;}
#define LEDGER(F) F(homeCoins) F(otherCoins) F(homeSand) F(otherSand) F(homeTools) F(otherTools) F(npcCharges) F(produced) F(crafted) F(fitted) F(used) F(sandLots) F(toolLots) F(paidSand) F(paidTools) F(cancelled) F(npcReturned) F(shortage) F(sand) F(charges) F(condensed) F(forged) F(sifted) F(fees)
J encode(const Farm& b){J j={{"v",1},{"order",nullptr},{"last",b.last}};
#define W(k) j[#k]=b.k;
 LEDGER(W)
#undef W
 if(b.order){auto&o=*b.order;j["order"]={{"owner",o.player?"player":"npc"},{"item",item(o.sand)},{"start",o.start},{"deadline",o.deadline},{"arrive",o.arrive},{"carrier",o.carrier}};}
 return j;
}
Farm read(const Session&w){
 Farm b;auto&j=w.freight;if(!j.is_object())bad();if(j.empty())return b;
 if(j.size()!=27||!j.contains("v")||n(j.at("v"))!=1||!j.contains("order")||!j.contains("last")||!j.at("last").is_string()||j.at("last").get_ref<const std::string&>().size()>512)bad();
 b.last=j.at("last").get<std::string>();
#define R(k) if(!j.contains(#k))bad();b.k=n(j.at(#k));
 LEDGER(R)
#undef R
 U lockedS=0,lockedT=0,cashHome=0,cashOther=0;
 if(!j.at("order").is_null()){
  const auto& k=j.at("order");if(!k.is_object()||k.size()!=6)bad();
  for(const char*f:{"owner","item","start","deadline","arrive","carrier"})if(!k.contains(f))bad();
  if((k["owner"]!="player"&&k["owner"]!="npc")||(k["item"]!="sand"&&k["item"]!="sieve"))bad();
  Order o{k["owner"]=="player",k["item"]=="sand",n(k.at("start")),n(k.at("deadline")),n(k.at("arrive")),n(k.at("carrier"))};
  if(o.start>w.tick||o.deadline!=o.start+week||o.arrive<=o.start||o.arrive>o.deadline||
     (o.player?o.carrier!=1:(!w.byid.count(o.carrier)||o.carrier==1)))bad();
  if(o.sand){lockedS=2;cashOther=price+(o.player?fee:0);}else{lockedT=1;cashHome=price+(o.player?fee:0);}b.order=o;
 }
 // Each commodity has exactly one cyclic source/sink. All quantities checked before multiplying.
 if(2+b.produced!=b.homeSand+2*b.sandLots+lockedS||2*b.sandLots!=b.otherSand+2*b.crafted||
    b.crafted!=b.otherTools+b.toolLots+lockedT||b.toolLots!=b.homeTools+b.fitted||
    3*b.fitted!=b.npcCharges+b.used||b.npcCharges>3||
    b.condensed!=b.sand+2*b.forged||3*b.forged!=b.charges+b.sifted||b.charges>3||
    b.paidSand>b.sandLots||b.paidTools>b.toolLots||b.fees!=fee*(b.paidSand+b.paidTools)||
    capital+price*b.sandLots!=b.homeCoins+price*b.toolLots+fee*b.paidTools+cashHome||
    capital+price*b.toolLots!=b.otherCoins+price*b.sandLots+fee*b.paidSand+cashOther||
    b.produced>w.tick/24||b.crafted>w.tick/24||b.used>w.tick/24||b.shortage>w.tick/24||
    2*b.condensed+3*b.forged+b.sifted>w.tick+3)bad();
 return b;
}
#undef LEDGER
bool offer(const Farm&b,bool sand,bool player){if(b.order)return false;
 return sand?b.homeSand>=2&&b.otherSand<=1&&b.otherCoins>=price+(player?fee:0)
            :b.otherTools>=1&&b.homeTools==0&&b.npcCharges<=1&&b.homeCoins>=price+(player?fee:0);}
void hold(const Session&w,Farm&b,bool sand,bool player,U carrier){
 if(sand){b.homeSand-=2;b.otherCoins-=price+(player?fee:0);}else{--b.otherTools;b.homeCoins-=price+(player?fee:0);}
 b.order=Order{player,sand,w.tick,w.tick+week,w.tick+eta(w),carrier};
}
void refund(Farm&b){
 const auto o=*b.order;auto locked=price+(o.player?fee:0);
 if(o.sand){b.homeSand+=2;b.otherCoins+=locked;}else{++b.otherTools;b.homeCoins+=locked;}
 if(o.player)++b.cancelled;else ++b.npcReturned;b.order.reset();
}
void settle(Farm&b){
 const auto o=*b.order;
 if(o.sand){b.otherSand+=2;b.homeCoins+=price;++b.sandLots;if(o.player)++b.paidSand;}
 else{++b.homeTools;b.otherCoins+=price;++b.toolLots;if(o.player)++b.paidTools;}
 if(o.player)b.fees+=fee;b.order.reset();
}
J manifest(const Session&w,bool sand){return {{"from",source(w,sand)},{"to",target(w,sand)},{"item",item(sand)},{"label",label(sand)},{"quantity",qty(sand)},{"price",price},{"fee",fee},{"hours",eta(w)}};}
struct Reasons {std::string accept,deliver,cancel,condense,forge,sift;};
Reasons why(const Session&w,const Farm&b){
 Reasons x;const auto r=w.player.region;const bool on=r==1||r==other(w);const bool me=b.order&&b.order->player;
 const bool open=road(w).status!=map::Status::closed;
 if(!free_for(w,1)||w.tick>cult::year*1024-week)x.accept="当前状态或剩余时限不允许接运。";
 else if(!on)x.accept="请前往白露灵脉或相邻制器工坊接运。";
 else if(b.order)x.accept=me?"已有一份在途委托。":"商队正在运货，请等下个结算日。";
 else if(!open)x.accept="此段驿路封闭，暂不能发货。";
 else if(!offer(b,r==1,true))x.accept="本地无余货、对岸无缺口或买方钱不足。";
 if(!me){x.deliver=x.cancel="没有由你承运的货单。";}
 else if(!free_for(w,1)){x.deliver=x.cancel="当前无法办结货单。";}
 else if(w.tick>b.order->deadline)x.deliver="委托已经过期。";
 else if(r!=target(w,b.order->sand))x.deliver="须到货单标出的目的地交货。";
 if(!free_for(w,2))x.condense="当前无法连续凝砂两时。";else if(available(w,map::Resource::aura,r)<1)x.condense="本地没有可用的灵脉灵气。";
 if(!free_for(w,3))x.forge="当前无法连续炼器三时。";else if(b.charges)x.forge="灵筛尚可使用，请先耗尽耐久。";else if(b.sand<2||w.player.c.catalysts<1)x.forge="需要两份灵砂和一株晨露草。";
 if(!free_for(w,1))x.sift="当前无法行动。";else if(!b.charges)x.sift="尚无可用灵筛。";else if(available(w,map::Resource::herb,r)<2)x.sift="本地药池至少要有两株晨露草。";else if(w.player.c.catalysts>C-2)x.sift="药囊已满。";return x;
}
}
void Session::freight_check()const{(void)read(*this);}
J Session::freight_view()const{
 auto b=read(*this);const U r=player.region,peer=other(*this);
 auto x=why(*this,b);bool on=r==1||r==peer;J offers=J::array(),active=nullptr;
 if(on&&x.accept.empty())offers.push_back(manifest(*this,r==1));if(b.order&&b.order->player){active=manifest(*this,b.order->sand);active["deadline"]=b.order->deadline;}
 return {{"region",r},{"home",1},{"other",peer},{"station",on},{"roadOpen",road(*this).status!=map::Status::closed},{"offers",offers},{"active",active},
 {"inTransit",bool(b.order)},{"local",on?J{{"coins",r==1?b.homeCoins:b.otherCoins},{"sand",r==1?b.homeSand:b.otherSand},{"tools",r==1?b.homeTools:b.otherTools}}:J(nullptr)},
 {"enabled",{{"accept",x.accept.empty()},{"deliver",x.deliver.empty()},{"cancel",x.cancel.empty()},{"condense",x.condense.empty()},{"forge",x.forge.empty()},{"sift",x.sift.empty()}}},
 {"reasons",{{"accept",x.accept},{"deliver",x.deliver},{"cancel",x.cancel},{"condense",x.condense},{"forge",x.forge},{"sift",x.sift}}},
 {"sand",b.sand},{"charges",b.charges},{"delivered",b.paidSand+b.paidTools},{"cancelled",b.cancelled},{"fees",b.fees},
 {"npcDelivered",b.sandLots+b.toolLots-b.paidSand-b.paidTools},{"produced",b.produced},{"crafted",b.crafted},{"used",b.used},{"shortage",b.shortage},{"last",b.last}};
}
void Session::freight_action(const std::string&a,const J&p){
 if(!p.is_object())throw Error("BAD_PAYLOAD");const bool accept=a=="FreightAccept",deliver=a=="FreightDeliver",cancel=a=="FreightCancel",condense=a=="CondenseSand",forge=a=="ForgeSieve",sift=a=="SiftHerbs";
 if(!accept&&!deliver&&!cancel&&!condense&&!forge&&!sift)throw Error("UNKNOWN_ACTION");
 if(accept){if(p.size()!=1||!p.contains("to")||!p.at("to").is_number_integer()||p.at("to")<1||p.at("to")>32)throw Error("BAD_PAYLOAD");}
 else if(!p.empty())throw Error("BAD_PAYLOAD");
 auto b=read(*this);auto x=why(*this,b);U h=1;auto r=static_cast<map::Id>(player.region);
 if(accept){
  if(b.order)throw Error("FREIGHT_BUSY");if(!x.accept.empty())throw Error("FREIGHT_NO_OFFER");
  const bool sand=r==1;if(target(*this,sand)!=p.at("to").get<U>())throw Error("FREIGHT_WRONG_DEST");
  hold(*this,b,sand,true,1);b.last="你承接"+std::string(label(sand))+"货单，买方已锁定六枚货款和两枚运费。";
 }else if(deliver){
  if(!b.order||!b.order->player)throw Error("FREIGHT_NO_CONTRACT");if(!x.deliver.empty())throw Error("FREIGHT_NOT_READY");
  settle(b);b.last="交货入账，两枚运费已从托管款转入你的钱囊。";market_credit_carrier(*this,fee);
 }else if(cancel){
  if(!b.order||!b.order->player)throw Error("FREIGHT_NO_CONTRACT");if(!x.cancel.empty())throw Error("FREIGHT_NOT_READY");
  refund(b);b.last="你退还了货单，货物与托管款原数退回，未领运费。";
 }else if(condense){
  if(!x.condense.empty())throw Error("FORGE_NO_AURA");
  if(!terrain.take(terrain.first_pool(r,map::Resource::aura),1,tick).ok)throw Error("FORGE_NO_AURA");
  ++b.sand;++b.condensed;h=2;b.last="耗去一份灵脉灵气，凝成一份灵砂。";
 }else if(forge){
  if(!x.forge.empty())throw Error("FORGE_NOT_READY");b.sand-=2;--player.c.catalysts;b.charges=3;++b.forged;h=3;b.last="你把两份灵砂和一株药草炼成采药灵筛，可用三次。";
 }else{
  if(!x.sift.empty())throw Error("SIFT_NOT_READY");
  if(!terrain.take(terrain.first_pool(r,map::Resource::herb),2,tick).ok)throw Error("SIFT_NOT_READY");
  --b.charges;++b.sifted;player.c.catalysts+=2;b.last="灵筛损去一格耐久，两株晨露草自药圃收入囊中。";
 }
 freight=encode(b);note(r,b.last);advance(h);
}
void Session::freight_expire(){
 if(freight.empty()||freight.at("order").is_null())return;
 const auto& o=freight.at("order");if(o.at("owner")!="player"||tick<=o.at("deadline").get<U>())return;
 auto b=read(*this);const auto r=source(*this,b.order->sand);refund(b);b.last="驿运期满，货物与托管灵钱已原数退还。";freight=encode(b);note(r,b.last);
}
void Session::freight_day(){
 auto b=read(*this);const auto peer=other(*this);Citizen*home=nullptr,*smith=nullptr,*witness=nullptr;
 for(auto& a:people){if(!a.c.alive||a.c.expires<=tick||a.passage)continue;
  if(a.region==1&&!home&&a.c.pending.cmd.kind==cult::Action::idle)home=&a;
  if(a.region==peer){if(!witness)witness=&a;if(!smith&&a.c.pending.cmd.kind==cult::Action::idle&&a.c.catalysts>=1)smith=&a;}
  if(home&&smith&&witness)break;
 }
 const bool open=road(*this).status!=map::Status::closed;
 if(b.order&&!b.order->player){
  const auto o=*b.order;
  if(!open||tick>o.deadline){refund(b);b.last="路况失约，行会撤回商车，将封存货款和货物退回两岸。";}
  else if(tick>=o.arrive){settle(b);b.last="行会商队交割"+std::string(label(o.sand))+"，买方的六枚灵钱转入发货站。";}
 }
 if(home&&b.homeSand<4&&terrain.take(terrain.first_pool(1,map::Resource::aura),1,tick).ok){++b.produced;++b.homeSand;}
 if(smith&&b.otherSand>=2&&b.otherTools<2){
  b.otherSand-=2;--smith->c.catalysts;++b.crafted;++b.otherTools;
 }
 if(home){
  if(!b.npcCharges&&b.homeTools){--b.homeTools;++b.fitted;b.npcCharges=3;}
  if(b.npcCharges&&home->c.catalysts<=C-2&&terrain.take(terrain.first_pool(1,map::Resource::herb),2,tick).ok){
   --b.npcCharges;++b.used;home->c.catalysts+=2;
  }else if(!b.npcCharges)++b.shortage;
 }
 // The co-op posts open loads on every third morning before scheduling its next run.
 // Thus the player can join mid-save instead of losing every later bid to an instant NPC dispatch.
 if(!b.order&&open&&(tick/24)%3!=0&&tick<=cult::year*1024-week){
  // Preference follows shortages: send the finished tool home first, else restock sand.
  if(witness&&offer(b,false,false)){hold(*this,b,false,false,witness->id);}
  else if(home&&offer(b,true,false)){hold(*this,b,true,false,home->id);}
 }
 freight=encode(b);
}
} // namespace asc::slice
