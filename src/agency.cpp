#include "ascension/agency.hpp"
#include <algorithm>
#include <limits>
#include <tuple>
namespace asc::agency {
namespace {
Hour plus(Hour a,Hour b) {const auto max=std::numeric_limits<Hour>::max();return a>max-b?max:a+b;}
int pct(int x){return std::clamp(x,0,100);}
Hour delay(unsigned count){constexpr Hour table[]={2,4,8,16,24};return table[std::min(count,5u)-1];}
bool usable(const Candidate& c){return c.known && c.eligible;}
struct Option { const Candidate* c{}; int raw{}, effective{}; bool sticky{}, repeatedly_failed{}; };
bool before(const Option& a,const Option& b){
    if(!b.c)return a.c!=nullptr;
    if(!a.c)return false;
    if(a.repeatedly_failed!=b.repeatedly_failed)return !a.repeatedly_failed;
    if(a.effective!=b.effective)return a.effective>b.effective;
    if(a.sticky!=b.sticky)return a.sticky;
    return a.c->id<b.c->id;
}
bool contains(const Candidate& c,const Plan& p,ActionIntent a){
    if(c.id==p.candidate && p.length>0 && p.cursor<p.length){
        for(unsigned i=p.cursor;i<p.length;++i)if(p.steps[i]==a)return true;
        return false;
    }
    if(c.action==a)return true;
    for(unsigned i=0;i<c.tail_count;++i)if(c.tail[i]==a)return true;
    return false;
}
}
int utility(Factors f, Personality p, unsigned horizon) noexcept {
    int a=p.short_sighted && horizon>24?0:pct(f.aspiration);
    int r=pct(f.risk); if(p.cautious)r=std::min(100,r*3/2);
    int promise=std::min(100,pct(f.promise)+(p.loyal && f.promise>0?20:0));
    int n=4*pct(f.need)+2*a+2*promise+pct(f.trust)+pct(f.benefit)-2*r-pct(f.duration);
    return n>=0?n/8:-((-n+7)/8);
}
bool adopt_short_goal(AgentMind& m,Id goal){
    if(!goal)return false;
    for(auto g:m.short_goals)if(g==goal)return true;
    for(auto& g:m.short_goals)if(!g){g=goal;return true;}
    return false;
}
void retire_goal(AgentMind& m,Id goal){
    if(!goal)return;
    if(m.aspiration==goal)m.aspiration=0;
    for(auto& g:m.short_goals)if(g==goal)g=0;
    if(m.plan.goal_ref==goal)m.plan={};
}
void observed_subject_gone(AgentMind& m,Id subject){
    if(!subject)return;
    for(unsigned i=m.plan.cursor;i<std::min<unsigned>(3,m.plan.length);++i)
        if(m.plan.steps[i].target==subject){m.plan={};break;}
}
bool plan_step(const AgentMind& m,ActionIntent& out) noexcept {
    const auto& p=m.plan;
    if(!p.candidate || p.length>p.steps.size() || p.cursor>=p.length)return false;
    out=p.steps[p.cursor];return true;
}
Decision choose(AgentMind& m,std::span<const Candidate> cs,Hour now,Needs needs){
    Decision d;d.next_review=plus(now,6);
    if(m.has_decided && now<=m.last_decision){d.why=Why::duplicate_tick;return d;}
    if(cs.size()>8){d.why=Why::invalid_candidates;return d;}
    for(std::size_t i=0;i<cs.size();++i){
        if(cs[i].id==0 || cs[i].tail_count>2){d.why=Why::invalid_candidates;return d;}
        for(std::size_t j=0;j<i;++j)if(cs[i].id==cs[j].id){d.why=Why::invalid_candidates;return d;}
    }
    const Hour day=now/24;
    const bool urgent=needs.hunger>=90 || needs.severe_injury;
    if(!m.has_decided || m.decision_day!=day){m.rounds_today=0;m.decision_day=day;}
    if(!urgent && m.rounds_today>=4){d.why=Why::quota;d.next_review=plus(now,24-now%24);return d;}
    m.has_decided=true;m.last_decision=now;if(!urgent)++m.rounds_today;
    if(m.plan.length>3 || m.plan.cursor>=m.plan.length)m.plan={};
    std::array<Option,2> top{};
    for(const auto& c:cs){
        ++d.examined;
        if(!usable(c))continue;
        bool blocked=false,repeated=false;
        for(const auto& f:m.failures)if(contains(c,m.plan,f.action)){
            if(now<f.due){blocked=true;d.next_review=std::min(d.next_review,f.due);}
            repeated|=f.count>=3;
        }
        if(blocked)continue;
        const bool sticky=!urgent && c.id==m.plan.candidate;
        const int raw=utility(c.inputs,m.personality,c.horizon_hours);
        Option o{&c,raw,raw+(sticky?5:0),sticky,repeated};
        if(before(o,top[0])){top[1]=top[0];top[0]=o;}
        else if(before(o,top[1]))top[1]=o;
    }
    if(!top[0].c){m.plan={};return d;}
    for(const auto& o:top)if(o.c)d.top[d.ranked++]={o.c->id,o.raw,o.effective};
    const auto& c=*top[0].c;
    if(c.id!=m.plan.candidate){
        m.plan={};m.plan.candidate=c.id;m.plan.goal_ref=c.goal_ref;m.plan.length=static_cast<std::uint8_t>(1+c.tail_count);
        m.plan.steps[0]=c.action;for(unsigned i=0;i<c.tail_count;++i)m.plan.steps[i+1]=c.tail[i];
    }
    d.why=Why::selected;d.intent=m.plan.steps[m.plan.cursor];return d;
}
void succeeded(AgentMind& m,ActionIntent a){
    std::erase_if(m.failures,[&](const auto& f){return f.action==a;});
    ActionIntent actual;
    if(plan_step(m,actual) && actual==a && ++m.plan.cursor==m.plan.length)m.plan={};
}
void failed(AgentMind& m,ActionIntent a,Id reason,Id version,Hour now){
    if(!reason)return;
    auto f=std::find_if(m.failures.begin(),m.failures.end(),[&](const auto& x){return x.action==a && x.reason==reason;});
    if(f==m.failures.end()){
        if(m.failures.size()>=16)f=std::min_element(m.failures.begin(),m.failures.end(),[](const auto& x,const auto& y){
            return std::tie(x.due,x.last,x.action.verb,x.action.target,x.reason)<std::tie(y.due,y.last,y.action.verb,y.action.target,y.reason);});
        else{m.failures.emplace_back();f=std::prev(m.failures.end());}
        *f=Failure{a,reason,version,0,0,now};
    } else if(now<=f->last) return; // duplicated/late feedback is not an additional attempt
    f->version=std::max(f->version,version);f->count=std::min(5u,f->count+1);f->last=now;f->due=plus(now,delay(f->count));
    ActionIntent actual;if(plan_step(m,actual) && actual==a)m.plan={};
}
bool observed_change(AgentMind& m, ActionIntent a,Id version,Hour now){
    bool changed=false;
    for(auto& f:m.failures)if(f.action==a && version>f.version && now>=f.last){
        f.version=version;f.due=now;f.count=0;changed=true;
    }
    return changed;
}
namespace {
const auto remembered=[](auto& s,Id event){return std::find_if(s.ordinary.begin(),s.ordinary.end(),[&](const auto& m){return m.event==event;});};
auto relation_pos(auto& s,Id subject){return std::lower_bound(s.relations.begin(),s.relations.end(),subject,
    [](const auto& rel,Id id){return rel.subject<id;});}
bool weaker(const Memory& a,const Memory& b){
    const auto weight=[](const auto& m){return unsigned(m.salience)*m.strength_bp;};
    return std::tuple{weight(a),a.received,a.event}<std::tuple{weight(b),b.received,b.event};
}
}
const Memory* belief(const Social& s,Id event){auto i=remembered(s,event);return i==s.ordinary.end()?nullptr:&*i;}
int trust(const Social& s,Id subject){
    auto i=relation_pos(s,subject);return i!=s.relations.end() && i->subject==subject?i->trust:0;
}
bool knows_ref(const Social& s,Fact f,Id id){
    return std::any_of(s.critical.begin(),s.critical.end(),[&](const auto& r){return r.kind==f && r.id==id;});
}
Candidate from_local(const AgentMind& m,const Social& s,const Opportunity& o,Hour now){
    Candidate c;c.id=o.id;c.action=o.action;c.goal_ref=o.goal;c.horizon_hours=o.horizon_hours;
    c.known=o.locally_perceived;c.eligible=o.eligible;auto& f=c.inputs;
    f.need=pct(o.relief);f.benefit=pct(o.benefit);f.risk=pct(o.risk);f.duration=pct(o.duration);
    if(o.goal && m.aspiration==o.goal)f.aspiration=100;
    else if(o.goal && std::find(m.short_goals.begin(),m.short_goals.end(),o.goal)!=m.short_goals.end())f.aspiration=60;
    f.trust=(trust(s,o.peer)+100)/2;
    if(o.contract && knows_ref(s,Fact::contract,o.contract))f.promise=80;
    if(o.news_event){
        const auto* b=belief(s,o.news_event);
        if(!b || b->received>now || now>=b->expires){c.known=false;return c;}
        // Work on a projected strength so callers need not tick every NPC each hour.
        auto power=b->strength_bp;auto d=b->last_decay_day;
        while(d<now/24 && power>1000){power=static_cast<std::uint16_t>(unsigned(power)*95/100);++d;}
        if(power<=1000){c.known=false;return c;}
        const int signal=int(b->valence)*power/10000;
        f.benefit=pct(f.benefit+signal);f.risk=pct(f.risk-signal);
    }
    return c;
}
void decay(Social& s,Hour now){
    const Hour day=now/24;
    for(auto& m:s.ordinary){
        // At most 45 iterations before the forget threshold, even on a huge time jump.
        while(m.last_decay_day<day && now<m.expires && m.strength_bp>1000){
            m.strength_bp=static_cast<std::uint16_t>(unsigned(m.strength_bp)*95/100);++m.last_decay_day;
        }
    }
    std::erase_if(s.ordinary,[&](const auto& m){return now>=m.expires || m.strength_bp<=1000;});
}
bool relay(const News& n,News& copy,Hour arrival,unsigned reliability){
    if(!n.event || n.hops>=2 || reliability>10000 || n.strength_bp>10000 || n.arrival<n.origin ||
       arrival<n.arrival || arrival>=plus(n.origin,std::min<Hour>(n.ttl,72)))return false;
    News result=n;result.hops=static_cast<std::uint8_t>(n.hops+1);result.channel=Channel::rumor;result.arrival=arrival;
    result.strength_bp=static_cast<std::uint16_t>(unsigned(n.strength_bp)*reliability/10000);
    result.ttl=std::min<Hour>(n.ttl,72);copy=result;return true;
}
Ingest receive(Social& s,const News& n,Hour now){
    if(!n.event || !n.subject || n.arrival<n.origin || !n.ttl || n.strength_bp>10000 ||
       n.salience>100 || n.valence < -100 || n.valence>100 || n.hops>2 ||
       (n.channel==Channel::direct && (n.hops!=0 || n.arrival!=n.origin)) ||
       (n.channel==Channel::rumor && !n.hops) || (n.fact!=Fact::other && !n.fact_ref))return Ingest::invalid;
    if(now<n.arrival)return Ingest::not_arrived;
    const bool firsthand=n.channel==Channel::direct;
    const Hour expiry=plus(n.origin,firsthand?n.ttl:std::min<Hour>(n.ttl,72));
    if(now>=expiry)return Ingest::expired;
    if(n.strength_bp<=1000 && !firsthand)return Ingest::too_weak;
    decay(s,now);
    auto old=remembered(s,n.event);
    const bool confirmation=old!=s.ordinary.end();
    if(confirmation && (old->firsthand || !firsthand))return Ingest::duplicate;
    if(firsthand && n.outcome!=Outcome::none){
        auto pos=relation_pos(s,n.subject);
        if(pos==s.relations.end() || pos->subject!=n.subject)pos=s.relations.insert(pos,{n.subject,0,0,0});
        // Direct events arrive locally in committed (hour,event ID) order.
        // High water mark also prevents replay after ordinary memory eviction.
        if(std::tie(n.origin,n.event)<=std::tie(pos->last_origin,pos->last_event))return Ingest::duplicate;
        pos->trust=std::clamp(pos->trust+(n.outcome==Outcome::kept?8:-15),-100,100);
        pos->last_origin=n.origin;pos->last_event=n.event;
    }
    if(firsthand && n.fact!=Fact::other && !knows_ref(s,n.fact,n.fact_ref)){
        if(s.critical.size()>=16)s.critical.erase(s.critical.begin());
        s.critical.push_back({n.fact,n.fact_ref,n.subject});
    }
    Memory m{n.event,n.subject,n.origin,now,expiry,now/24,n.strength_bp,n.salience,n.valence,firsthand};
    if(confirmation)*old=m;
    else if(n.strength_bp>1000){
        if(s.ordinary.size()<32)s.ordinary.push_back(m);
        else{
            auto victim=std::min_element(s.ordinary.begin(),s.ordinary.end(),weaker);
            if(weaker(*victim,m))*victim=m;
        }
    }
    return confirmation?Ingest::confirmed:Ingest::accepted;
}
} // namespace asc::agency
