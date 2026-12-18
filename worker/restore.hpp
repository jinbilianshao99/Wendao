#pragma once
#include "person_codec.hpp"
#include <memory>
// Decode in a detached Session. Nothing is published until all bounds, refs,
// ledgers and the canonical read-back digest have been verified by store.cpp.
namespace asc::store {
inline std::unique_ptr<slice::Session> restore_projection(const slice::J& w,const slice::J& meta){
 using namespace slice;
 auto ok=[](bool b){if(!b)throw Error("SAVE_INVARIANT");};
 auto nums=[&](auto& a,const J& x){ok(x.is_array()&&x.size()==a.size());for(size_t i=0;i<a.size();++i){ok(x.at(i).is_number_unsigned());a[i]=x.at(i).template get<U>();}};
 ok((w.at("format")==2||w.at("format")==3||w.at("format")==4||w.at("format")==5||w.at("format")==6||w.at("format")==7)&&meta.at("seed")==w.at("seed")&&w.at("name")==meta.at("name")&&w.at("tick")==meta.at("tick"));
 auto s=std::make_unique<Session>(w.at("seed").get<U>(),w.at("name").get<std::string>());
 s->tick=w.at("tick").get<U>();s->revision=meta.at("revision").get<U>();s->paused=meta.at("paused").get<bool>();ok(s->tick<=cult::year*1024);
 s->terrain=map::Map::restore(s->seed,w.at("map").get_ref<const std::string&>());
 s->atlas=map::Notebook::restore(s->terrain,w.at("atlas").get_ref<const std::string&>());
 ok(s->atlas.page(1)!=nullptr);for(unsigned r=1;r<=32;++r)if(auto p=s->atlas.page(r))ok(p->tick<=s->tick);
 nums(s->pantry,w.at("pantry"));nums(s->food_made,w.at("foodMade"));nums(s->food_used,w.at("foodUsed"));nums(s->lastRegionalBirth,w.at("lastRegionalBirth"));nums(s->job_totals,w.at("jobs"));
 std::array<U,8> ct{};nums(ct,w.at("counters"));std::tie(s->serial,s->births,s->deaths,s->nonwaiting,s->issued,s->failed,s->promotions,s->next_id)=std::tie(ct[0],ct[1],ct[2],ct[3],ct[4],ct[5],ct[6],ct[7]);
 const auto& actors=w.at("actors");ok(actors.is_array()&&actors.size()>=1000&&actors.size()<=100000&&s->next_id==actors.size()+1&&actors.size()==1000+s->births);
 s->people.clear();s->people.reserve(actors.size()-1);s->byid.clear();s->wake.clear();U dead=0;
 for(size_t i=0;i<actors.size();++i){auto a=decode_person(actors.at(i));ok(a.id==i+1&&a.c.id==a.id&&a.c.now<=s->tick&&a.region>=1&&a.region<=32&&a.clan>=1&&a.clan<=8&&a.parent<a.id&&a.otherParent<a.id&&a.partner<s->next_id&&a.bornTick<=s->tick);if(a.passage){const auto& j=*a.passage;const auto* e=s->terrain.route(j.path.edges.at(0));auto from=j.path.nodes.at(0),to=j.path.nodes.at(1);ok(e&&((e->a==from&&e->b==to)||(e->b==from&&e->a==to)));U normal=e->hours+e->transfer,slow=2*e->hours+e->transfer;ok((j.path.hours==normal||j.path.hours==slow)&&(!j.budget||j.budget==normal||j.budget==slow));}if(!a.c.alive)++dead;
 if(a.id==1){ok(a.c.now==s->tick);s->player=std::move(a);continue;}if(a.c.alive){ok(a.due>s->tick);s->wake.emplace(a.due,s->people.size());}s->byid[a.id]=s->people.size();s->people.push_back(std::move(a));}
 ok(dead==s->deaths&&s->failed<=s->issued);
 for(unsigned r=1;r<=32;++r)ok(s->food_made[r]<=std::numeric_limits<U>::max()-64&&s->food_used[r]<=64+s->food_made[r]&&64+s->food_made[r]-s->food_used[r]==s->pantry[r]);
 s->feed.clear();ok(w.at("chronicle").is_array()&&w.at("chronicle").size()<=96);U last=0;
 for(auto&e:w.at("chronicle")){ok(e.size()==5);Log v{e[0].get<U>(),e[1].get<U>(),e[2].get<U>(),e[3].get<U>(),e[4].get<std::string>()};ok(v.tick<=s->tick&&v.id>last&&v.id<=s->serial&&v.parent<v.id&&v.region>=1&&v.region<=32);last=v.id;s->feed.push_back(std::move(v));}
 s->messages.clear();ok(w.at("mail").is_array()&&w.at("mail").size()<=100000);
 for(auto&m:w.at("mail")){ok(m.is_array()&&m.size()==15);Message x;x.at=m[0].get<U>();x.to=m[1].get<U>();auto& n=x.news;
 n.event=m[2].get<U>();n.subject=m[3].get<U>();n.origin=m[4].get<U>();n.arrival=m[5].get<U>();n.strength_bp=m[6].get<uint16_t>();n.salience=m[7].get<uint16_t>();n.valence=m[8].get<int16_t>();n.hops=m[9].get<uint8_t>();n.channel=agency::Channel(m[10].get<unsigned>());n.fact=agency::Fact(m[11].get<unsigned>());n.outcome=agency::Outcome(m[12].get<int>());n.fact_ref=m[13].get<U>();n.ttl=m[14].get<U>();
 ok(x.at>s->tick&&x.at==n.arrival&&x.to>=2&&x.to<s->next_id&&n.origin<=s->tick&&n.event<=s->serial&&m[10].get<unsigned>()<=2&&m[11].get<unsigned>()<=4);s->messages.push_back(x);}
 if(w.at("format")>=3){const auto& p=w.at("play");ok(p.is_object()&&p.size()==(w.at("format")==7?13U:w.at("format")==6?11U:w.at("format")==5?9U:(w.at("format")==4?7U:4U))&&p.at("marketEpoch").is_number_unsigned());s->marketEpoch=p.at("marketEpoch").get<U>();ok(s->marketEpoch<=s->tick);s->combat=p.at("combat");s->market=p.at("market");s->favors=p.at("favor");s->combat_check();s->favor_check();} else {s->marketEpoch=s->tick;}
 if(w.at("format")>=4){
   const auto& p=w.at("play");ok(p.at("expansionEpoch").is_number_unsigned());
   s->expansionEpoch=p.at("expansionEpoch").get<U>();ok(s->expansionEpoch<=s->tick);
   s->freight=p.at("freight");s->guild=p.at("guild");s->freight_check();s->guild_check();
 }else{s->expansionEpoch=s->tick;}
 if(w.at("format")>=5){
   const auto& p=w.at("play");ok(p.at("talesEpoch").is_number_unsigned());s->talesEpoch=p.at("talesEpoch").get<U>();
   ok(s->talesEpoch<=s->tick);s->tales=p.at("tales");s->tales_check();
 }else{s->talesEpoch=s->tick;}
 if(w.at("format")>=6){const auto& p=w.at("play");ok(p.at("ruinsEpoch").is_number_unsigned());s->ruinsEpoch=p.at("ruinsEpoch").get<U>();ok(s->ruinsEpoch<=s->tick);s->ruins=p.at("ruins");s->ruins_check();}else{s->ruinsEpoch=s->tick;}
 if(w.at("format")>=7){const auto& p=w.at("play");ok(p.at("sectsEpoch").is_number_unsigned());s->sectsEpoch=p.at("sectsEpoch").get<U>();ok(s->sectsEpoch<=s->tick);s->sects=p.at("sects");s->sects_check();}else{s->sectsEpoch=s->tick;}
 s->market_check();
 return s;
}
} // namespace asc::store
