#include "ascension/kernel.hpp"
#include <algorithm>
#include <bit>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>

namespace asc {
U mix(U x) noexcept {
    x+=0x9e3779b97f4a7c15ULL;
    x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;
    x=(x^(x>>27))*0x94d049bb133111ebULL;
    return x^(x>>31);
}
std::uint32_t Pcg::next() noexcept {
    const U old=state;state=old*6364136223846793005ULL+inc;
    const auto x=static_cast<std::uint32_t>(((old>>18)^old)>>27);
    return std::rotr(x,static_cast<int>(old>>59));
}
Pcg Pcg::seeded(U initial,U stream) noexcept {
    Pcg p{0,(stream<<1)|1U};p.next();p.state+=initial;p.next();return p;
}
std::uint32_t Pcg::bounded(std::uint32_t bound){
    if(!bound)throw std::invalid_argument("zero RNG bound");
    const std::uint32_t floor=(0U-bound)%bound;
    for(;;){auto r=next();if(r>=floor)return r%bound;}
}
namespace {
constexpr U maxu=std::numeric_limits<U>::max();
// Stable schema and very small built-in content; no map/economy/cultivation systems yet.
constexpr std::array<GenesisActor,3> default_genesis={{{1,876000,12},{2,700800,5},{3,2,7}}};
void cmd_fields(std::ostream& o,const Command& c){
    o<<c.tick<<' '<<c.client<<' '<<c.seq<<' '<<c.actor<<' '<<unsigned(c.kind)<<' '
     <<c.target<<' '<<c.amount<<' '<<c.duration;
}
Receipt reject(std::string_view s){return {false,s,0,0};}
}
World::World(U seed):World(seed,default_genesis){}
World::World(U seed,std::span<const GenesisActor> genesis):seed_(seed){
    if(genesis.empty()||genesis.size()>8192)throw std::invalid_argument("genesis requires 1..8192 entities");
    std::vector<GenesisActor> sorted(genesis.begin(),genesis.end());
    std::sort(sorted.begin(),sorted.end(),[](auto a,auto b){return a.id<b.id;});
    std::ostringstream content;content.imbue(std::locale::classic());content<<"m1.genesis.1";
    for(const auto& [id,ttl,money]:sorted){
        if(!id||id==maxu||people_.contains(id)||!ttl||ttl>8640000||money>maxu-genesis_supply_)
            throw std::invalid_argument("invalid/duplicate genesis entity or overflowing total supply");
        next_entity_=id+1;genesis_supply_+=money;
        content<<';'<<id<<":0:"<<ttl<<':'<<money;
        people_.emplace(id,Actor{id,0,ttl,money,0,0,0,{}});
        streams_.emplace(id,Pcg::seeded(mix(seed^id),mix(id)));
        auto e=emit_event("Born",id,0,0,money);
        ledger_.push_back({e,0,id,money,false}); // explicit genesis source
    }
    content_digest_=sha256(content.str());
}
U World::emit_event(std::string_view kind,U actor,U other,U parent,U amount,U action){
    const U id=static_cast<U>(events_.size())+1;
    events_.push_back({id,tick_,kind,actor,other,parent,amount,action});return id;
}
void World::release(const Action& a){
    if(a.cmd.kind==Kind::pay)people_.at(a.cmd.actor).reserved-=a.cmd.amount;
}
void World::reap(){
    for(auto& [id,p]:people_)if(p.alive()&&p.expires<=tick_){
        p.died=tick_;const auto death=emit_event("Died",id);
        for(auto it=actions_.begin();it!=actions_.end();){
            auto const& a=it->second;
            if(a.cmd.actor==id||(a.cmd.kind==Kind::pay&&a.cmd.target==id)){
                release(a);emit_event("CancelledByDeath",a.cmd.actor,id,death,0,a.id);
                it=actions_.erase(it);
            }else ++it;
        }
        if(p.balance){
            ledger_.push_back({death,id,id,p.balance,true});
            p.estate+=p.balance;p.balance=0;
        }
    }
}
void World::finish_due(){
    std::vector<U> due;
    for(const auto& [id,a]:actions_)if(a.due<=tick_)due.push_back(id);
    std::sort(due.begin(),due.end(),[&](U i,U j){
        const auto &x=actions_.at(i),&y=actions_.at(j);
        return std::tie(x.due,x.cmd.actor,x.cmd.seq,x.id)<std::tie(y.due,y.cmd.actor,y.cmd.seq,y.id);
    });
    for(auto id:due){
        const auto a=actions_.at(id);
        auto& actor=people_.at(a.cmd.actor);
        if(a.cmd.kind==Kind::pay){
            auto& dest=people_.at(a.cmd.target);const U n=a.cmd.amount;
            // Death already released any action involving a tombstone. Total supply is bounded at genesis.
            release(a);actor.balance-=n;dest.balance+=n;
            const U e=emit_event("Paid",actor.id,dest.id,a.start_event,n,id);
            ledger_.push_back({e,actor.id,dest.id,n,false});
        }else{
            // Work on a private stream; publish only together with the committed result.
            auto next=streams_.at(actor.id);const U gain=1+next.bounded(3);
            actor.focus+=gain;streams_.at(actor.id)=next;
            emit_event("RetreatCompleted",actor.id,0,a.start_event,gain,id);
        }
        actions_.erase(id);
    }
}
Receipt World::accept(const Command& c){
    if(auto i=committed_.find(c.key());i!=committed_.end())
        return i->second.first==c?i->second.second:reject("ID_CONFLICT");
    if(!c.client||!c.seq)return reject("BAD_ID");
    if(c.tick!=tick_)return reject("STALE_TICK");
    auto pi=people_.find(c.actor);
    if(pi==people_.end())return reject("NO_ACTOR");
    auto& p=pi->second;if(!p.alive())return reject("DEAD");
    if(c.kind!=Kind::retreat&&c.kind!=Kind::pay)return reject("BAD_KIND");
    if(c.kind==Kind::pay){
        if(!c.amount||c.duration!=1||c.target==c.actor)return reject("BAD_ARGUMENT");
        auto dest=people_.find(c.target);
        if(dest==people_.end()||!dest->second.alive())return reject("BAD_TARGET");
        if(p.balance-p.reserved<c.amount)return reject("INSUFFICIENT");
    }else if(c.target||c.amount||!c.duration||c.duration>168)return reject("BAD_ARGUMENT");
    if(tick_>maxu-c.duration)return reject("TIME_OVERFLOW");
    for(const auto& [_,a]:actions_)if(a.cmd.actor==c.actor)return reject("BUSY");
    // Genesis caps lifetime at 8640000 h; focus and asset sums cannot overflow.
    if(next_action_==maxu)return reject("ID_EXHAUSTED");
    const U id=next_action_++;
    if(c.kind==Kind::pay)p.reserved+=c.amount;
    const U e=emit_event(c.kind==Kind::pay?"PayStarted":"RetreatStarted",c.actor,c.target,0,c.amount,id);
    actions_.emplace(id,Action{id,tick_+c.duration,e,c});
    Receipt r{true,"ACCEPTED",id,e};committed_.emplace(c.key(),std::make_pair(c,r));return r;
}
std::vector<Reply> World::step(std::span<const Command> input){
    if(tick_==maxu)throw std::overflow_error("clock exhausted");
    // Frame size is a transport contract; reject before *any* world progress.
    if(input.size()>128)throw std::length_error("more than 128 commands in one boundary");
    reap();finish_due(); // phase 3: no daily economic systems registered in M1.
    std::vector<Command> q(input.begin(),input.end()); // phase 4: frozen input
    const auto rank=[&](U actor){return mix(seed_^mix(tick_)^mix(actor));};
    std::sort(q.begin(),q.end(),[&](auto const& x,auto const& y){
        return std::tuple(x.tick,rank(x.actor),x.actor,x.seq,x.client,x.kind,x.target,x.amount,x.duration)
             < std::tuple(y.tick,rank(y.actor),y.actor,y.seq,y.client,y.kind,y.target,y.amount,y.duration);
    });
    std::map<Key,Command> by_key;std::set<Key> conflicts;
    for(const auto& c:q){
        auto [i,inserted]=by_key.emplace(c.key(),c);
        if(!inserted&&i->second!=c)conflicts.insert(c.key());
    }
    std::vector<Reply> replies;replies.reserve(q.size());
    for(const auto& c:q){
        // Never apply either of two ambiguous fresh payloads, regardless of arrival order.
        Receipt r;
        if(committed_.contains(c.key())){
            r=accept(c);
        }else if(auto old=failed_receipts_.find(c.key());old!=failed_receipts_.end()){
            r=old->second.first==c?old->second.second:reject("ID_CONFLICT");
        }else if(conflicts.contains(c.key())||ambiguous_keys_.contains(c.key())){
            if(c.client&&c.seq)ambiguous_keys_.insert(c.key());
            r=reject("ID_CONFLICT");
        }else{
            r=accept(c);
            if(!r.accepted&&c.client&&c.seq)failed_receipts_.emplace(c.key(),std::make_pair(c,r));
        }
        replies.push_back({c,r});
    }
    ++tick_;return replies; // phase 6: the boundary is externally observable only after this.
}
std::string World::canonical() const{
    std::ostringstream o;o.imbue(std::locale::classic());
    o<<"WDC1 1 PCG32-XSH-RR-1 "<<content_digest_<<' '<<seed_<<' '<<tick_<<' '<<next_action_<<' '
     <<next_entity_<<' '<<events_.size()+1<<'\n';
    for(auto const& [id,p]:people_){
        o<<"E "<<id<<' '<<p.born<<' '<<p.expires<<' '<<p.balance<<' '<<p.reserved<<' '<<p.estate<<' '<<p.focus<<' ';
        if(p.died)o<<*p.died;else o<<'-';o<<'\n';
    }
    for(auto const& [id,p]:streams_)o<<"R "<<id<<' '<<p.state<<' '<<p.inc<<'\n';
    for(auto const& [id,a]:actions_){o<<"A "<<id<<' '<<a.due<<' '<<a.start_event<<' ';cmd_fields(o,a.cmd);o<<'\n';}
    for(auto const& [_,p]:committed_){o<<"C ";cmd_fields(o,p.first);o<<' '<<p.second.action<<' '<<p.second.event<<'\n';}
    for(auto const& e:events_)o<<"V "<<e.id<<' '<<e.tick<<' '<<e.kind<<' '<<e.actor<<' '<<e.other<<' '<<e.parent<<' '<<e.amount<<' '<<e.action<<'\n';
    for(auto const& l:ledger_)o<<"L "<<l.event<<' '<<l.from<<' '<<l.to<<' '<<l.amount<<' '<<l.estate_credit<<'\n';
    return o.str();
}
std::string World::digest() const{return sha256(canonical());}
bool World::valid() const{
    U total=0;std::map<U,U> reserved,reconstructed,estates;std::set<U> busy;
    for(const auto& [id,a]:actions_){
        if(id!=a.id||!people_.contains(a.cmd.actor)||!people_.at(a.cmd.actor).alive()||
           a.due<tick_||!busy.insert(a.cmd.actor).second||a.start_event==0||a.start_event>events_.size())return false;
        if(a.cmd.kind==Kind::pay)reserved[a.cmd.actor]+=a.cmd.amount;
    }
    for(const auto& l:ledger_){
        if(l.event==0||l.event>events_.size()||!people_.contains(l.to))return false;
        if(l.from!=0){if(reconstructed[l.from]<l.amount)return false;reconstructed[l.from]-=l.amount;}
        (l.estate_credit?estates:reconstructed)[l.to]+=l.amount;
    }
    for(const auto& [id,p]:people_){
        if(id!=p.id||p.reserved>p.balance||p.reserved!=reserved[id]||p.balance!=reconstructed[id]||
           p.estate!=estates[id]||(!p.alive()&&(p.balance||p.reserved))||!streams_.contains(id)||!(streams_.at(id).inc&1))return false;
        total+=p.balance+p.estate;
    }
    for(std::size_t i=0;i<events_.size();++i){const auto& e=events_[i];
        if(e.id!=i+1||e.parent>=e.id||!people_.contains(e.actor)||(i&&e.tick<events_[i-1].tick))return false;
    }
    return total==genesis_supply_;
}
}
