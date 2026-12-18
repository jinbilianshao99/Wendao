#include "ascension/worldbook.hpp"
#include "ascension/transit.hpp"
#include "ascension/demography.hpp"
#include "ascension/slice.hpp"
#include <algorithm>
#include <bit>
#include <tuple>
#include <limits>
namespace asc::slice {
namespace {
using V=agency::Verb;
constexpr U day=24,year=cult::year,workspan=24*10;
const char* verb(V v){static const char* words[]{"歇息","务农","云游","递信","修炼","采药","助人","避雨"};return words[static_cast<unsigned>(v)];}
std::string realm(cult::Realm r){static const char* names[]{"凡人","炼气","筑基","金丹","元婴"};return names[unsigned(r)];}
std::string nm(U id){static const char* surnames[]{"林","沈","谢","叶","陆","许","程","周"};return std::string(surnames[id%8])+"修士"+std::to_string(id);}
U number(const J&p,const char*k,U low,U high){if(!p.contains(k)||!p.at(k).is_number_integer())throw Error("BAD_PAYLOAD");const auto&v=p.at(k);if(!v.is_number_unsigned()&&v.get<int64_t>()<0)throw Error("BAD_PAYLOAD");U n=v.get<U>();if(n<low||n>high)throw Error("BAD_PAYLOAD");return n;}
Citizen make(U id,U seed,U tick,U region,U parent=0){ Citizen a;auto f=mix(id^seed);a.id=id;a.bornTick=tick;a.parent=parent;a.clan=1+f%8;a.region=region;a.role=unsigned((f>>8)%5);a.c=cult::create(id,seed,tick);a.mind.personality={bool(f&4),bool(f&8),bool(f&16)};a.mind.aspiration=a.role+1;a.stores=2;return a;}
void require(cult::Code c){if(c!=cult::Code::ok)throw Error("CULT_"+std::string(cult::name(c)));}

const std::array<const char*,24> catalog={"水","谷物","灵气","晨露草","朱砂","竹","木","石","铁","铜","盐","布","纸","油","蜜","茶","墨","藤","玉","陶","皮","绳","炭","砂"};
}
Session::Session(U s,std::string n):seed(s),player_name(std::move(n)),terrain(s),player(make(1,s,0,1)){
 for(unsigned r=1;r<=32;++r)pantry[r]=64;
 for(U i=2;i<=1000;i++){auto f=mix(i+s);auto a=make(i,s,0,(i==2?1:1+f%32));a.genesisAgeHours=((f>>17)%50)*year;a.c.expires-=a.genesisAgeHours;a.due=std::max<U>(1+(f>>35)%workspan,(12*year> a.genesisAgeHours)?12*year-a.genesisAgeHours:0);byid[i]=people.size();wake.emplace(a.due,people.size());people.push_back(std::move(a));}
 atlas.record(map::Notebook::capture(terrain,1,tick,static_cast<map::Id>(estimate_qi(1))));
 note(1,"你来到白露药镇。药圃和乡民都在这里；先观察，再选择自己的路。");
}
void Session::note(U region,std::string s,U parent){++serial; if(feed.size()>=96)feed.erase(feed.begin());feed.push_back({tick,serial,parent,region,std::move(s)});}
U Session::estimate_qi(U region)const{auto p=terrain.pool(terrain.first_pool((map::Id)region,map::Resource::aura));return p?8000+6000ULL*p->stock/std::max(1u,p->capacity):9000;}
bool Session::harvest(Citizen&a){auto id=terrain.first_pool((map::Id)a.region,map::Resource::herb);if(!id||!terrain.take(id,1,tick).ok)return false;++a.c.catalysts;return true;}
void Session::imprint(Citizen& a,Citizen& b,U e){
 agency::News news;news.event=e;news.subject=a.id;news.origin=tick;news.arrival=tick;news.valence=5;news.outcome=agency::Outcome::kept;news.salience=65;
 agency::receive(b.social,news,tick);news.subject=b.id;agency::receive(a.social,news,tick);
 auto edges=terrain.region((map::Id)a.region)->routes;if(edges.empty())return;
 auto edge=terrain.route(edges.front());U other=edge->a==a.region?edge->b:edge->a;
 auto it=std::find_if(people.begin(),people.end(),[&](const Citizen& v){return v.region==other&&v.c.alive;});
 agency::News copy;if(it!=people.end()&&agency::relay(news,copy,tick+edge->hours,8000)){messages.push_back({tick+edge->hours,it->id,copy});}
}
void Session::activate(size_t ix){auto& a=people[ix];auto transition=cult::advance_to(a.c,tick);
 for(unsigned i=0;i<transition.count;++i)if(transition.events[i].kind==cult::Outcome::success)++promotions;
 if(!a.c.alive){a.passage.reset();a.job={};if(auto i=byid.find(a.partner);i!=byid.end()&&people[i->second].partner==a.id)people[i->second].partner=0;a.partner=0;++deaths;note(a.region,nm(a.id)+"寿尽，留下了生前的见闻。");return;}
 if(a.job.verb==V::travel){
    if(!a.passage)throw Error("MISSING_NPC_JOURNEY");
    const auto state=transit::step(terrain,*a.passage);a.region=a.passage->node;
    if(state==map::Phase::moving){
        a.due=std::min<map::U>(a.c.expires,transit::due(tick,1));
        wake.emplace(a.due,ix);return; // no decision, meal, or movement shortcut
    }
    if(state==map::Phase::arrived)agency::succeeded(a.mind,a.job);
    else{auto e=terrain.route(static_cast<map::Id>(a.job.target));agency::failed(a.mind,a.job,2,e?e->version:0,tick);++failed;a.last_fail=tick;}
    a.passage.reset();
 }
 else if(a.job.verb!=V::wait)agency::succeeded(a.mind,a.job);
 if(a.stores){--a.stores;}else if(pantry[a.region]){--pantry[a.region];++food_used[a.region];}else ++a.stockouts;
 // One bounded decision at completion of a committed occupation, not one global scan per clock tick.
 agency::decay(a.social,tick);auto entropy=mix(seed^a.id^(tick/day));auto const& region=*terrain.region((map::Id)a.region);auto rid=region.routes[entropy%region.routes.size()];auto road=terrain.route(rid);
 auto hp=terrain.pool(terrain.first_pool((map::Id)a.region,map::Resource::herb));
 const int urge=pantry[a.region]<48?100:20;const int weather=int((entropy>>12)%70);
 std::array<agency::Candidate,5> options{};
 auto set=[&](unsigned j,V v,U t,agency::Factors f,bool available){options[j].id=(U(j+1)<<32)|t;options[j].action={v,t};options[j].inputs=f;options[j].eligible=available;options[j].known=true;};
 set(0,V::work,a.region,{urge+int(entropy%10),a.role==0?90:20,20,30,35,5,5},true);
 set(1,V::forage,hp?hp->id:0,{a.c.catalysts?12:65,a.role==1?85:25,5,20,40,6,6},hp&&hp->stock);
 set(2,V::cultivate,a.region,{int((entropy>>7)%80),a.role==2?95:50,10,20,30,a.c.fatigue_bp>7500?85:4,8}, a.role==2||mix(a.id^seed)%11==0);
 set(3,V::travel,rid,{weather,a.role==3?95:30,15,std::min(90,40+agency::trust(a.social,1)),40,16,10},road->status!=map::Status::closed);
 set(4,V::shelter,a.region,{int(a.c.fatigue_bp/100)+(weather>60?8:0),a.role==4?75:10,5,20,20,1,2},true);
 auto decision=agency::choose(a.mind,options,tick);auto job=decision.intent;bool ok=true;U delay=workspan+(entropy%49);
 switch(job.verb){
 case V::work:{U made=4+(entropy%7);pantry[a.region]+=made;food_made[a.region]+=made;break;}
 case V::forage:ok=harvest(a);break;
 case V::cultivate:{if(a.c.catalysts&&a.c.progress_q>=cult::threshold(a.c.realm)&&a.c.realm!=cult::Realm::soul&&tick>=a.c.cooldown_until&&tick>=a.c.injured_until){ok=cult::begin_breakthrough(a.c,++a.actionID)==cult::Code::ok;delay=1;}
 else ok=cult::begin_practice(a.c,++a.actionID,delay,cult::Manual::breath,unsigned(estimate_qi(a.region)))==cult::Code::ok;break;}
 case V::shelter:ok=cult::begin_rest(a.c,++a.actionID,delay)==cult::Code::ok;break;
 case V::travel:{
     a.passage=transit::plan(terrain,static_cast<map::Id>(a.region),map::Observation{rid,road->status,road->version});
     ok=a.passage.has_value();delay=1;break;
 }
 default:delay=6;break;
 }
 ++issued;
 if(ok){a.job=job;if(job.verb!=V::wait){++nonwaiting;++job_totals[unsigned(job.verb)];a.mask|=U{1}<<unsigned(job.verb);a.decade_mask|=U{1}<<unsigned(job.verb);a.last_work=tick;}if((entropy&511)==0){note(a.region,nm(a.id)+"选择了"+verb(job.verb)+"。");}else ++serial;}
 else{a.job={};++failed;a.last_fail=tick;agency::failed(a.mind,job,1,hp?hp->version:0,tick);delay=6;}
 a.due=std::min(a.c.expires,tick+std::max<U>(1,delay));wake.emplace(a.due,ix);
}
void Session::season_day(){terrain.regrow(1);if(tick>marketEpoch)market_day();
 if(tick>expansionEpoch){freight_day();guild_day();}
 if(tick>talesEpoch)tales_day();
 if(tick>ruinsEpoch)ruins_day();
 if(tick>sectsEpoch)sects_day();
 if(tick%(90*day)==0){auto const& routes=terrain.routes();size_t i=mix(seed+tick/(90*day))%routes.size();for(size_t k=0;k<routes.size();++k){auto const&r=routes[(i+k)%routes.size()];if(r.shortcut){auto next=r.status==map::Status::open?map::Status::closed:map::Status::open;terrain.set_status(r.id,next);note(r.a,next==map::Status::closed?"山雨阻断近道，旅人须改行。":"雨歇，旧道重开。");break;}}}
 // Monthly: a real resident pair, co-parent cooldown, actual stores and a regional carrying cap.
 if(tick%cult::month)return;
 std::array<std::vector<family::Adult>,33> homes;
 for(auto& a:people){
    const bool living=a.c.alive && a.c.expires>tick;
    if(living)homes[a.region].push_back({a.id,a.bornTick,a.genesisAgeHours,a.parent,a.otherParent,a.partner,a.lastBirthTick,a.stores,true});
    if(tick%(10*year)==0){a.previous_mask=a.decade_mask;a.decade_mask=0;}
 }
 for(U r=1;r<=32;++r){
    auto& h=homes[r];
    const auto p=family::plan(tick,r,seed,h.size() + ((player.c.alive && player.region==r)?1U:0U),pantry[r],h,lastRegionalBirth[r]);
    if(!p)continue;
    auto& a=people[byid.at(p->first)];auto& b=people[byid.at(p->second)];
    a.stores-=p->from_first;b.stores-=p->from_second;pantry[r]-=p->from_pantry;food_used[r]+=p->from_pantry;
    a.partner=b.id;b.partner=a.id;a.lastBirthTick=b.lastBirthTick=lastRegionalBirth[r]=tick;
    auto child=make(next_id++,seed,tick,r,a.id);child.otherParent=b.id;child.clan=a.clan;
    // 30 rations are allocated: the 2 starting rations are transferred, not produced from nothing.
    child.stores=std::min<U>(2,family::child_grain);
    child.due=tick+12*year+(mix(seed^child.id^tick)%workspan);
    ++births;byid[child.id]=people.size();wake.emplace(child.due,people.size());
    people.push_back(std::move(child));note(r,"两位家人筹足了三十日口粮，迎来新丁。");
 }
}
void Session::advance(U hours){
 if(hours>year*1024||tick>year*1024-hours)throw Error("TIME_LIMIT");
 U end=tick+hours;
 while(tick<end){U next=std::min(end,day*(1+tick/day));if(favors.contains("deadline")){U expired=favors.at("deadline").get<U>()+1;if(tick<expired)next=std::min(next,expired);}
 const auto order=freight.find("order");
 if(order!=freight.end()&&order->is_object()&&order->value("owner",std::string{})=="player"){
     const U deadline=order->at("deadline").get<U>();if(tick<=deadline)next=std::min(next,deadline+1);
 }
 if(player.c.alive){next=std::min(next,player.c.expires);if(!player.c.warned&&player.c.expires>cult::month&&player.c.expires-cult::month>tick)next=std::min(next,player.c.expires-cult::month);if(player.c.pending.cmd.kind!=cult::Action::idle)next=std::min(next,player.c.pending.due);}if(!wake.empty())next=std::min(next,wake.begin()->first);for(auto&m:messages)next=std::min(next,m.at);tick=next;
 auto tr=cult::advance_to(player.c,tick);if(tr.warned)note(player.region,"你的寿元只余三十日，可考虑突破或留下安排。");for(unsigned i=0;i<tr.count;++i){auto &e=tr.events[i];if(e.kind==cult::Outcome::practice_done){note(player.region,"吐纳结束，修为和疲劳已更新。");}else if(e.kind==cult::Outcome::rested){note(player.region,"休息结束，疲劳降低。");}else if(e.kind==cult::Outcome::taught){note(player.region,"求教完成，修士传授了一点心得。");}else if(e.kind==cult::Outcome::success){++promotions;note(player.region,"突破成功，寿元增长。");}else if(e.kind==cult::Outcome::failed)note(player.region,"突破未成，养伤后再试。");else if(e.kind==cult::Outcome::died){++deaths;note(player.region,"你已寿尽，仍可旁观世界。");}}
 if(!favors.empty())favor_expire();
 if(freight.contains("order"))freight_expire();
 if(tick%day==0)season_day();
 for(auto it=messages.begin();it!=messages.end();){if(it->at>tick){++it;continue;}auto f=byid.find(it->to);if(f!=byid.end()&&people[f->second].c.alive)agency::receive(people[f->second].social,it->news,tick);it=messages.erase(it);}
 while(!wake.empty()&&wake.begin()->first==tick){auto ix=wake.begin()->second;wake.erase(wake.begin());activate(ix);}
 }
}
void Session::action(const std::string& act,const J&p,bool record){
 if(!p.is_object())throw Error("BAD_PAYLOAD");
 bool bout=combat.value("active",false);
 if(bout && act!="CombatTurn" && act!="Pause")throw Error("BOUT_BUSY");
 if(act=="Advance")advance(number(p,"hours",1,year));
 else if(act=="Pause"){if(!p.contains("paused")||!p["paused"].is_boolean())throw Error("BAD_PAYLOAD");paused=p["paused"].get<bool>();}
 else{if(!player.c.alive)throw Error("DEAD");
 if(act=="Challenge"||act=="CombatTurn") {if(act=="Challenge"&&tick+24>year*1024)throw Error("TIME_LIMIT");combat_action(act,p);}
 else if(act=="Brew"||act=="Trade"||act=="TakeElixir"){if(tick+24>year*1024)throw Error("TIME_LIMIT");market_action(act,p);}
 else if(act=="Commission"||act=="Deliver"||act=="Abandon"){if(tick+1>year*1024)throw Error("TIME_LIMIT");favor_action(act,p);}
 else if(act=="FreightAccept"||act=="FreightDeliver"||act=="FreightCancel"||act=="CondenseSand"||act=="ForgeSieve"||act=="SiftHerbs"){
     const U cost=act=="ForgeSieve"?3:act=="CondenseSand"?2:1;
     if(tick+cost>year*1024)throw Error("TIME_LIMIT");
     if(act=="FreightAccept"){if(p.size()!=1)throw Error("BAD_PAYLOAD");(void)number(p,"to",1,32);}
     else if(!p.empty())throw Error("BAD_PAYLOAD");
     freight_action(act,p);
 }
 else if(act=="GuildJoin"||act=="GuildLeave"||act=="GuildAid"||act=="GuildClaim"){
     if(tick+1>year*1024)throw Error("TIME_LIMIT");
     if(!p.empty())throw Error("BAD_PAYLOAD");
     guild_action(act,p);
 }
 else if(act=="SectJoin"||act=="SectLeave"||act=="SectDuty"||act=="SectTrain"){sects_action(act,p);}
 else if(act=="RuinSurvey"||act=="RuinStudy"||act=="RuinHarvest"){ruins_action(act,p);}
 else if(act=="TaleSeek"||act=="TaleGive"||act=="TaleGuide"){tales_action(act,p);}
 else if(act=="Work"){U amount=5;pantry[player.region]+=amount;food_made[player.region]+=amount;note(player.region,"务农收获五份口粮，存入本地粮仓。");advance(24);}
 else if(act=="Gather"){if(!harvest(player))throw Error("NO_STOCK");note(player.region,"采得一株晨露草，可作突破之引。");advance(1);}
 else if(act=="Move"){
    auto from=static_cast<map::Id>(player.region),to=static_cast<map::Id>(number(p,"to",1,32));
    auto local=map::Notebook::capture(terrain,from,tick,static_cast<map::Id>(estimate_qi(from)));
    if(from==to||!atlas.discovered(to,local))throw Error("UNKNOWN_ROUTE");
    auto observations=atlas.roads(local);auto j=transit::plan(terrain,from,to,observations);
    if(!j)throw Error("ROAD_CLOSED");
    atlas.record(std::move(local));
    while(j->phase==map::Phase::moving&&player.c.alive){
        advance(1);if(!player.c.alive)break;
        auto prev=j->node;transit::step(terrain,*j);player.region=j->node;
        if(prev!=j->node || j->phase==map::Phase::blocked)
            atlas.record(map::Notebook::capture(terrain,j->node,tick,static_cast<map::Id>(estimate_qi(j->node))));
    }
    note(player.region,j->phase==map::Phase::arrived?"抵达目的地。":"行程中止，停在最近安全节点。");}
 else if(act=="Cultivate"||act=="Rest"){auto h=number(p,"hours",1,720);auto cmd=player.actionID+1;auto m=p.value("manual",std::string("breath"));if(m!="breath"&&m!="stillness")throw Error("BAD_PAYLOAD");require(act=="Cultivate"?cult::begin_practice(player.c,cmd,h,m=="breath"?cult::Manual::breath:cult::Manual::stillness,unsigned(estimate_qi(player.region))):cult::begin_rest(player.c,cmd,h));++player.actionID;advance(h);}
 else if(act=="Breakthrough"){require(cult::begin_breakthrough(player.c,player.actionID+1));++player.actionID;advance(1);}
 else if(act=="Interact"||act=="Learn"){auto id=number(p,"npc",2,1000000);auto i=byid.find(id);if(i==byid.end()||people[i->second].region!=player.region||!people[i->second].c.alive)throw Error("NOT_PRESENT");auto& b=people[i->second];if(act=="Learn"){require(cult::seek_teacher(player.c,player.actionID+1,true));++player.actionID;}note(player.region,act=="Learn"?"你向修士求教，约定指点六个时辰。":"你与"+nm(id)+"交谈，交换了在此地的见闻。");imprint(player,b,serial);advance(act=="Learn"?6:1);}
 else throw Error("UNKNOWN_ACTION");}
 ++revision;if(record)journal.push_back({{"action",act},{"payload",p}});
}
namespace {
J intent(agency::ActionIntent a){return J::array({unsigned(a.verb),a.target});}
J person(const Citizen&a){
 const auto&m=a.mind;J failures=J::array(),steps=J::array(),mem=J::array(),rels=J::array(),refs=J::array();
 for(auto&x:m.failures)failures.push_back({intent(x.action),x.reason,x.version,x.count,x.due,x.last});
 for(auto x:m.plan.steps)steps.push_back(intent(x));
 for(auto&x:a.social.ordinary)mem.push_back({x.event,x.subject,x.origin,x.received,x.expires,x.last_decay_day,x.strength_bp,x.salience,x.valence,x.firsthand});
 for(auto&x:a.social.relations)rels.push_back({x.subject,x.trust,x.last_origin,x.last_event});
 for(auto&x:a.social.critical)refs.push_back({unsigned(x.kind),x.id,x.subject});
 J passage=nullptr;if(a.passage){const auto& p=*a.passage;passage=J::array({p.path.nodes,p.path.edges,p.path.hours,p.node,p.leg,p.spent,p.budget,p.elapsed,unsigned(p.phase)});}
 return J::array({a.id,a.parent,a.clan,a.region,a.stores,a.mask,a.due,a.actionID,intent(a.job),passage,a.role,a.decade_mask,a.previous_mask,a.last_work,a.last_fail,a.stockouts,a.bornTick,a.genesisAgeHours,a.otherParent,a.partner,a.lastBirthTick,cult::canonical(a.c),m.aspiration,m.short_goals,{m.personality.loyal,m.personality.cautious,m.personality.short_sighted},m.plan.candidate,m.plan.goal_ref,steps,m.plan.length,m.plan.cursor,m.decision_day,m.last_decision,m.rounds_today,m.has_decided,failures,mem,rels,refs});
}
}
J Session::authority()const{
 J actors=J::array(),mail=J::array(),log=J::array();actors.push_back(person(player));for(auto& a:people)actors.push_back(person(a));
 for(auto& x:messages){auto& n=x.news;mail.push_back({x.at,x.to,n.event,n.subject,n.origin,n.arrival,n.strength_bp,n.salience,n.valence,n.hops,unsigned(n.channel),unsigned(n.fact),int(n.outcome),n.fact_ref,n.ttl});}
 for(auto&x:feed)log.push_back({x.tick,x.id,x.parent,x.region,x.text});
 return {{"format",7},{"play",{{"sects",sects},{"sectsEpoch",sectsEpoch},{"ruins",ruins},{"ruinsEpoch",ruinsEpoch},{"tales",tales},{"talesEpoch",talesEpoch},{"expansionEpoch",expansionEpoch},{"freight",freight},{"guild",guild},{"marketEpoch",marketEpoch},{"combat",combat},{"market",market},{"favor",favors}}},{"seed",seed},{"tick",tick},{"name",player_name},{"map",terrain.canonical()},{"atlas",atlas.canonical()},{"actors",std::move(actors)},{"pantry",pantry},{"foodMade",food_made},{"foodUsed",food_used},{"lastRegionalBirth",lastRegionalBirth},{"jobs",job_totals},{"mail",mail},{"chronicle",log},{"counters",{serial,births,deaths,nonwaiting,issued,failed,promotions,next_id}}};
}
std::string Session::hash()const{return sha256(authority().dump());}
J Session::snapshot()const{
 const auto &p=player;J regs=J::array(),loc=J::array(),news=J::array(),links=J::array();
 map::Page local;
 if(p.c.alive){auto here=static_cast<map::Id>(p.region);local=map::Notebook::capture(terrain,here,tick,static_cast<map::Id>(estimate_qi(here)));}
 const auto observed=atlas.roads(local);
 for(const auto& r:terrain.regions()){const map::Page* seen=r.id==local.id?&local:atlas.page(r.id);
    J ns=J::array();if(seen)for(auto& ex:seen->exits)if(ex.road.status!=map::Status::closed)ns.push_back(ex.neighbor);
    auto wb=worldbook_region(r.id); const auto itinerary=(p.c.alive && r.id!=p.region && atlas.discovered(r.id,local))?terrain.known_path(static_cast<map::Id>(p.region),r.id,observed):std::optional<map::Walk>{};
    regs.push_back({{"publicName",wb.at("name")},{"travelHours",itinerary?J(itinerary->hours):J(nullptr)},{"travelPath",itinerary?J(itinerary->nodes):J::array()},{"province",wb.at("province")},{"landmark",seen?wb.at("landmark"):J("")},{"lore",seen?wb.at("lore"):J("")},{"id",r.id},{"x",r.x},{"y",r.y},{"name",seen?wb.at("name"):J("")},
        {"terrain",seen?seen->terrain:""},{"neighbors",ns},{"known",bool(seen)},
        {"lastSeen",seen?J(seen->tick):J(nullptr)},{"qi",seen?int(seen->qi):-1},{"stock",seen?int(seen->stock):-1}});
 }
 for(auto&a:people)if(a.c.alive&&p.region==a.region){loc.push_back({{"id",a.id},{"name",nm(a.id)},{"region",a.region},{"activity",verb(a.job.verb)},{"trust",agency::trust(a.social,p.id)},{"sect",a.clan},{"parentId",a.parent},{"otherParentId",a.otherParent},{"partner",a.partner}});}
 for(auto&ev:feed)if(ev.region==p.region){news.push_back("时辰 "+std::to_string(ev.tick)+"："+ev.text);links.push_back({{"id",ev.id},{"parent",ev.parent},{"tick",ev.tick},{"text",ev.text}});}
 auto cv=combat_view(),mv=market_view();auto paths=paths_view(cv,mv);
 return {{"worldbook",worldbook_view()},{"sects",sects_view()},{"ruins",ruins_view()},{"tales",tales_view()},{"freight",freight_view()},{"guild",guild_view()},{"combat",std::move(cv)},{"market",std::move(mv)},{"favor",favor_view()},{"paths",std::move(paths)},{"seed",seed},{"tick",tick},{"revision",revision},{"paused",paused},{"player",{{"id",p.id},{"name",player_name},{"region",p.region},{"hp",p.c.alive?(p.c.injured_until>tick?65:100):0},{"progress",p.c.progress_q},{"fatigue",p.c.fatigue_bp},{"herbs",p.c.catalysts},{"realm",realm(p.c.realm)},{"alive",p.c.alive},{"threshold",cult::threshold(p.c.realm)},{"expires",p.c.expires},{"root",p.c.root_bp}}},{"regions",regs},{"npcs",loc},{"events",news},{"chronicle",links},{"hash",hash()}};
}
J Session::annual(unsigned y)const{
 U alive=0,diverse=0,noPlan=0,stockout=0,realmCount[5]{},accounted=0,problems=!terrain.valid();
 auto count=[&](const Citizen&a,bool npc){if(!cult::valid(a.c)||a.region<1||a.region>32||a.clan<1||a.clan>8)++problems;
 if(a.c.alive){++alive;++realmCount[unsigned(a.c.realm)];if(npc&&a.genesisAgeHours+tick-a.bornTick>=12*year){++accounted;diverse+=std::popcount(y%10?a.decade_mask:a.previous_mask)>=2;noPlan+=tick>a.last_work+7*day&&a.last_fail>a.last_work;stockout+=a.stockouts>0;}}};
 count(player,false);for(auto&a:people)count(a,true);
 for(unsigned r=1;r<=32;++r)if(64+food_made[r]!=pantry[r]+food_used[r])++problems;
 return {{"year",y},{"seed",seed},{"tick",tick},{"alive",alive},{"deaths",deaths},{"births",births},{"events",serial},{"nonwaiting",nonwaiting},{"hash",hash()},{"regions",terrain.regions().size()},{"sects",8},{"lineages",8},{"playableOrders",3},{"items",catalog.size()},{"deciders",accounted},{"diverse",diverse},{"withoutAlternative",noPlan},{"everMissedRation",stockout},{"promotions",promotions},{"realms",realmCount},{"failures",failed},{"jobs",job_totals},{"invariantViolations",problems}};
}
}
