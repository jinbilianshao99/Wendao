#pragma once
#include "ascension/slice.hpp"
#include <algorithm>
#include <limits>

// The format-2 Citizen projection in src/slice.cpp::person(). This is only a
// strict decoder: cross-person/reference validation and digest comparison are
// performed on the detached Session before it can replace the live world.
namespace asc::slice {
namespace person_codec_detail {
inline void require(bool b){if(!b)throw Error("SAVE_PERSON_INVARIANT");}
inline void array(const J& x,std::size_t n){require(x.is_array()&&x.size()==n);}
inline void within(const J& x,std::size_t n){require(x.is_array()&&x.size()<=n);}
inline U u(const J& x,U max=std::numeric_limits<U>::max()){
    U v{};
    if(x.is_number_unsigned())v=x.get<U>();
    else {
        require(x.is_number_integer());
        const auto signed_v=x.get<std::int64_t>();require(signed_v>=0);v=static_cast<U>(signed_v);
    }
    require(v<=max);return v;
}
inline int i(const J& x,int min,int max){
    if(x.is_number_unsigned())return static_cast<int>(u(x,static_cast<U>(max)));
    require(x.is_number_integer());const auto v=x.get<std::int64_t>();
    require(v>=min&&v<=max);return static_cast<int>(v);
}
inline bool b(const J& x){require(x.is_boolean());return x.get<bool>();}
inline agency::ActionIntent intent(const J& x){
    array(x,2);return {static_cast<agency::Verb>(u(x[0],static_cast<U>(agency::Verb::shelter))),u(x[1])};
}
inline map::Journey passage(const J& x,const Citizen& a){
    array(x,9);
    // Format 2 persists *NPC single-leg* journeys; a player route runs within
    // its command transaction and is never exposed as an intermediate save.
    array(x[0],2);array(x[1],1);
    const auto from=static_cast<map::Id>(u(x[0][0],32)),to=static_cast<map::Id>(u(x[0][1],32));
    const auto edge=static_cast<map::Id>(u(x[1][0],std::numeric_limits<map::Id>::max()));
    const U projected=u(x[2],std::numeric_limits<map::Id>::max());
    const auto node=static_cast<map::Id>(u(x[3],32));
    const auto leg=u(x[4],0),spent=u(x[5],std::numeric_limits<map::Id>::max());
    const auto budget=u(x[6],std::numeric_limits<map::Id>::max()),elapsed=u(x[7]);
    const auto phase=static_cast<map::Phase>(u(x[8],static_cast<U>(map::Phase::blocked)));
    require(from&&to&&from!=to&&edge&&edge==a.job.target&&node==from&&a.region==node&&projected&&
            phase==map::Phase::moving&&spent==elapsed&&((!spent&&!budget)||(spent&&spent<budget)));
    map::Journey j;j.path={{from,to},{edge},projected};j.node=node;j.leg=static_cast<std::size_t>(leg);
    j.spent=static_cast<map::Id>(spent);j.budget=static_cast<map::Id>(budget);j.elapsed=elapsed;j.phase=phase;
    return j;
}
} // namespace person_codec_detail

inline Citizen decode_person(const J& x){
    using namespace person_codec_detail;
    constexpr U end=cult::year*1024;
    constexpr U mask=255;
    array(x,38);
    Citizen a;auto& m=a.mind;auto& s=a.social;
    a.id=u(x[0],100000);a.parent=u(x[1],100000);a.clan=u(x[2],8);a.region=u(x[3],32);
    a.stores=u(x[4]);a.mask=u(x[5],mask);a.due=u(x[6],end+13*cult::year);a.actionID=u(x[7]);
    a.job=intent(x[8]);a.role=static_cast<std::uint32_t>(u(x[10],4));a.decade_mask=u(x[11],mask);
    a.previous_mask=u(x[12],mask);a.last_work=u(x[13],end);a.last_fail=u(x[14],end);a.stockouts=u(x[15]);
    a.bornTick=u(x[16],end);a.genesisAgeHours=u(x[17],49*cult::year);
    a.otherParent=u(x[18],100000);a.partner=u(x[19],100000);a.lastBirthTick=u(x[20],end);
    require(a.id&&a.clan&&a.region&&a.parent<a.id&&a.otherParent<a.id&&a.partner!=a.id&&
            (!a.bornTick || !a.genesisAgeHours)&& (!a.otherParent || (a.parent&&a.otherParent!=a.parent)));
    require(x[21].is_string());const auto& raw_c=x[21].get_ref<const std::string&>();require(raw_c.size()<=2048);
    a.c=cult::restore(std::string_view(raw_c));require(a.c.id==a.id);
    if(!x[9].is_null()){
        require(a.id!=1&&a.c.alive&&a.job.verb==agency::Verb::travel);
        a.passage=passage(x[9],a);
    }else require(a.job.verb!=agency::Verb::travel);
    m.aspiration=u(x[22]);array(x[23],m.short_goals.size());
    for(std::size_t n=0;n<m.short_goals.size();++n){
        const auto goal=u(x[23][n]);m.short_goals[n]=goal;
        if(goal)for(std::size_t p=0;p<n;++p)require(m.short_goals[p]!=goal);
    }
    array(x[24],3);m.personality={b(x[24][0]),b(x[24][1]),b(x[24][2])};
    m.plan.candidate=u(x[25]);m.plan.goal_ref=u(x[26]);array(x[27],m.plan.steps.size());
    for(std::size_t n=0;n<m.plan.steps.size();++n)m.plan.steps[n]=intent(x[27][n]);
    m.plan.length=static_cast<std::uint8_t>(u(x[28],3));m.plan.cursor=static_cast<std::uint8_t>(u(x[29],2));
    require(m.plan.candidate?(m.plan.cursor<m.plan.length)
                            :(!m.plan.goal_ref&&!m.plan.length&&!m.plan.cursor));
    for(unsigned k=m.plan.length;k<m.plan.steps.size();++k)require(m.plan.steps[k]==agency::ActionIntent{});
    m.decision_day=u(x[30],end/24);m.last_decision=u(x[31],end);
    m.rounds_today=static_cast<unsigned>(u(x[32],4));m.has_decided=b(x[33]);
    require(m.has_decided?(m.decision_day==m.last_decision/24)
                         :(!m.decision_day&&!m.last_decision&&!m.rounds_today&&!m.plan.candidate));
    within(x[34],16);m.failures.reserve(x[34].size());
    for(const auto& f:x[34]){
        array(f,6);agency::Failure d{intent(f[0]),u(f[1]),u(f[2]),static_cast<unsigned>(u(f[3],5)),u(f[4],end+24),u(f[5],end)};
        require(d.reason&&d.due>=d.last&&!std::any_of(m.failures.begin(),m.failures.end(),
                [&](const auto& y){return y.action==d.action&&y.reason==d.reason;}));m.failures.push_back(d);
    }
    within(x[35],32);s.ordinary.reserve(x[35].size());
    for(const auto& v:x[35]){
        array(v,10);agency::Memory z{u(v[0]),u(v[1],100000),u(v[2],end),u(v[3],end),u(v[4]),u(v[5],end/24),
               static_cast<std::uint16_t>(u(v[6],10000)),static_cast<std::uint16_t>(u(v[7],100)),
               static_cast<std::int16_t>(i(v[8],-100,100)),b(v[9])};
        require(z.event&&z.subject&&z.origin<=z.received&&z.received<z.expires&&z.last_decay_day>=z.received/24&&
                z.strength_bp>1000&&!std::any_of(s.ordinary.begin(),s.ordinary.end(),[&](const auto& y){return y.event==z.event;}));
        s.ordinary.push_back(z);
    }
    within(x[36],99999);s.relations.reserve(x[36].size());
    for(const auto& v:x[36]){
        array(v,4);agency::Relation z{u(v[0],100000),i(v[1],-100,100),u(v[2],end),u(v[3])};
        require(z.subject&&z.subject!=a.id&&z.last_event&&(s.relations.empty()||z.subject>s.relations.back().subject));
        s.relations.push_back(z);
    }
    within(x[37],16);s.critical.reserve(x[37].size());
    for(const auto& v:x[37]){
        array(v,3);agency::Reference z{static_cast<agency::Fact>(u(v[0],static_cast<U>(agency::Fact::lineage))),u(v[1]),u(v[2],100000)};
        require(z.kind!=agency::Fact::other&&z.id&&z.subject&&
                !std::any_of(s.critical.begin(),s.critical.end(),[&](const auto& y){return y.kind==z.kind&&y.id==z.id;}));
        s.critical.push_back(z);
    }
    return a;
}
} // namespace asc::slice
