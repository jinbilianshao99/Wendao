#include "ascension/cultivation.hpp"
#include <algorithm>
#include <charconv>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace asc::cult {
namespace {
constexpr std::array<U,4> gates{100,800,3600,14400};
constexpr std::array<U,4> extensions{20*year,80*year,250*year,600*year};
constexpr std::array<U,2> base{10,8};
constexpr U limit=std::numeric_limits<U>::max();
constexpr unsigned idx(Realm v) { return static_cast<unsigned>(v); }
constexpr unsigned idx(Manual v) { return static_cast<unsigned>(v); }
constexpr bool range(unsigned value,unsigned first,unsigned last) { return first<=value && value<=last; }
Code check(const Cultivator& s,const Request& r){
    if(!s.alive || s.now>=s.expires) return Code::dead;
    if(!r.id) return Code::invalid;
    if(r.id==s.last.id) return r==s.last?Code::duplicate:Code::conflict;
    if(r.id<s.last.id) return Code::stale_id;
    if(s.pending.cmd.kind!=Action::idle) return Code::busy;
    if(!r.hours || r.hours>month || r.hours>limit-s.now) return Code::invalid;
    return Code::ok;
}
void start(Cultivator& s,const Request& r,unsigned chance=0){
    s.last=r; s.pending={r,s.now,s.now+r.hours,s.progress_q,chance};
}
// A run has constant per-hour coefficients. Only the fractional component is multiplied by
// at most 720; multiplying the entire numerator over a run would unnecessarily risk overflow.
void practice_run(Cultivator& s,U hours,unsigned spirit){
    const auto& r=s.pending.cmd;
    auto& rem=s.remainder.at(idx(r.manual));
    const U n=base.at(idx(r.manual))*s.root_bp*r.env_bp*spirit;
    const U partial=rem+(n%denominator)*hours;
    s.progress_q+=hours*(n/denominator)+partial/denominator;
    rem=partial%denominator;
}
void elapsed(Cultivator& s,U hours){
    if(!hours) return;
    const auto& r=s.pending.cmd;
    if(r.kind==Action::practice){
        // The hour that crosses 6000 is not retroactively discounted.
        const U strong=s.fatigue_bp<=6000?
            std::min(hours,static_cast<U>((6000-s.fatigue_bp)/200+1)):0;
        practice_run(s,strong,r.spirit_bp);
        practice_run(s,hours-strong,std::max(4000U,r.spirit_bp-1000));
        s.fatigue_bp=static_cast<unsigned>(std::min<U>(10000,s.fatigue_bp+200*hours));
    } else if(r.kind==Action::rest){
        const U recovery=500*hours;
        s.fatigue_bp=recovery>=s.fatigue_bp?0:s.fatigue_bp-static_cast<unsigned>(recovery);
    }
}
void warn(Cultivator& s,Transition& result,U cut){
    const U due=s.expires>month?s.expires-month:0;
    if(!s.warned && cut>=due){
        s.warned=true; result.warned=true;
        U tick=std::max(due,s.now);
        if(!result.warning_count) result.warning_tick=tick;
        result.warning_ticks.at(result.warning_count++)=tick;
    }
}
Event report(const Cultivator& s,U when,U counted){
    const auto& p=s.pending;
    return {Outcome::none,when,s.id,p.cmd.id,counted,
        p.cmd.kind==Action::idle?s.progress_q:p.start_q,s.progress_q,
        p.cmd.kind==Action::breakthrough?U{1}:U{0},p.chance_bp,0,false,s.realm};
}
void complete(Cultivator& s,Event& e){
    switch(s.pending.cmd.kind){
    case Action::practice: e.kind=Outcome::practice_done; break;
    case Action::rest: e.kind=Outcome::rested; break;
    case Action::seek_teacher:
        s.teacher_bp=std::min(1000U,s.teacher_bp+500U); e.kind=Outcome::taught; break;
    case Action::breakthrough:{
        e.roll_bp=s.rng.bounded(10000); e.has_roll=true;
        if(e.roll_bp<e.chance_bp){
            s.expires+=extensions.at(idx(s.realm)); s.warned=false;
            s.realm=static_cast<Realm>(idx(s.realm)+1); ++s.successes;
            s.progress_q=0; s.remainder.fill(0); s.cooldown_until=s.now+24;
            e.kind=Outcome::success;
        } else {
            // floor(q*4/5) without overflowing.
            s.progress_q=(s.progress_q/5)*4+((s.progress_q%5)*4)/5;
            s.injured_until=s.now+48; s.cooldown_until=s.now+72; ++s.failures;
            e.kind=Outcome::failed;
        }
        break;
    }
    case Action::idle: throw std::logic_error("no active action");
    }
    e.realm=s.realm; e.after_q=s.progress_q; s.pending={};
}
}

Cultivator create(U actor_id,U world_seed,U now,U catalysts){
    if(!actor_id || now>limit-(1040*year)) throw std::invalid_argument("invalid birth");
    Cultivator s;
    auto genesis=Pcg::seeded(mix(world_seed^actor_id),mix(actor_id^0x6272697468ULL));
    s.id=actor_id;s.now=now;s.expires=now+(60U+genesis.bounded(31))*year;
    s.root_bp=5000+genesis.bounded(10001);s.foundation_bp=genesis.bounded(10001);s.catalysts=catalysts;
    s.rng=Pcg::seeded(mix(world_seed^actor_id),mix(actor_id^0x627265616bULL));
    return s;
}
U threshold(Realm r){return idx(r)<gates.size()?gates[idx(r)]:0;}
unsigned chance_bp(unsigned foundation,unsigned teacher,unsigned injury){
    if(!range(foundation,0,10000) || teacher>10000 || injury>10000) throw std::invalid_argument("basis points");
    const int d=static_cast<int>(foundation)-5000;
    const int half=d>=0?d/2:-((-d+1)/2);
    return static_cast<unsigned>(std::clamp(5000+half+static_cast<int>(teacher)-static_cast<int>(injury),1000,9000));
}
Code begin_practice(Cultivator& s,U id,U hours,Manual manual,unsigned env,unsigned spirit){
    Request r{id,Action::practice,hours,manual,env,spirit,0};
    auto c=check(s,r); if(c!=Code::ok) return c;
    // Max gain is 24q/h. Reject pathological near-overflow inputs rather than clamp hidden state.
    if(idx(manual)>=base.size() || !range(env,6000,16000) || !range(spirit,4000,10000) ||
       !range(s.root_bp,5000,15000) || s.progress_q>limit-hours*24) return Code::invalid;
    start(s,r);return Code::ok;
}
Code begin_rest(Cultivator& s,U id,U hours){
    Request r{id,Action::rest,hours};
    auto c=check(s,r); if(c!=Code::ok)return c;
    start(s,r);return Code::ok;
}
Code begin_breakthrough(Cultivator& s,U id,unsigned injury){
    Request r{id,Action::breakthrough,1,Manual::breath,0,0,injury};
    auto c=check(s,r); if(c!=Code::ok)return c;
    if(idx(s.realm)>=gates.size()) return Code::pinnacle;
    if(injury>10000 || s.now>limit-73 || s.expires>limit-extensions[idx(s.realm)] || s.spent==limit) return Code::invalid;
    if(s.now<s.injured_until) return Code::injured;
    if(s.now<s.cooldown_until) return Code::cooldown;
    if(s.progress_q<gates[idx(s.realm)]) return Code::insufficient;
    if(s.catalysts==0) return Code::material;
    const auto chance=chance_bp(s.foundation_bp,s.teacher_bp,injury);
    start(s,r,chance); --s.catalysts; ++s.spent; ++s.attempts; return Code::ok;
}
Code seek_teacher(Cultivator& s,U id,bool available){
    Request r{id,Action::seek_teacher,6};
    auto c=check(s,r); if(c!=Code::ok)return c;
    if(!available || s.teacher_bp>=1000) return Code::teacher_unavailable;
    start(s,r);return Code::ok;
}
Transition advance_to(Cultivator& s,U target){
    if(target<s.now) throw std::invalid_argument("cultivation clock cannot rewind");
    Transition result;
    while(s.alive && s.now<target){
        const bool active=s.pending.cmd.kind!=Action::idle;
        U cut=std::min(target,s.expires);
        if(active) cut=std::min(cut,s.pending.due);
        warn(s,result,cut);
        const bool dying=cut==s.expires;
        if(active) elapsed(s,cut-s.now-(dying?1:0));
        s.now=cut;
        if(dying){
            auto e=report(s,cut,active?cut-s.pending.start-1:0);
            if(s.pending.cmd.kind==Action::breakthrough) ++s.interrupted;
            e.kind=Outcome::died; result.events.at(result.count++)=e;
            s.pending={}; s.alive=false;
        } else if(active && cut==s.pending.due){
            auto e=report(s,cut,cut-s.pending.start);
            complete(s,e); result.events.at(result.count++)=e;
        }
    }
    s.now=target; return result;
}
bool valid(const Cultivator& s){
    if(!s.id || !s.expires || idx(s.realm)>4 || !range(s.root_bp,5000,15000) ||
       s.foundation_bp>10000 || s.teacher_bp>1000 || s.fatigue_bp>10000 ||
       s.remainder[0]>=denominator || s.remainder[1]>=denominator ||
       s.alive!=(s.now<s.expires) || !(s.rng.inc&1) || s.spent!=s.attempts) return false;
    const auto& p=s.pending;
    if(s.successes>s.attempts || s.failures>s.attempts-s.successes ||
       s.interrupted>s.attempts-s.successes-s.failures ||
       s.attempts-s.successes-s.failures-s.interrupted!=(p.cmd.kind==Action::breakthrough?1U:0U)) return false;
    if(p.cmd.kind==Action::idle) return true;
    if(!s.alive || !p.cmd.id || p.cmd!=s.last || p.start>s.now || p.due<=s.now ||
       p.due-p.start!=p.cmd.hours || !p.cmd.hours || p.cmd.hours>month) return false;
    switch(p.cmd.kind){
    case Action::practice:return idx(p.cmd.manual)<base.size() && range(p.cmd.env_bp,6000,16000) && range(p.cmd.spirit_bp,4000,10000);
    case Action::rest:return true;
    case Action::breakthrough:return idx(s.realm)<gates.size() && p.cmd.hours==1 && range(p.chance_bp,1000,9000);
    case Action::seek_teacher:return p.cmd.hours==6;
    case Action::idle:break;
    }
    return false;
}
std::string canonical(const Cultivator& s){
    std::ostringstream o; o.imbue(std::locale::classic());
    auto put=[&](auto... n){((o<<' '<<n),...);};
    auto request=[&](const Request& r){put(r.id,static_cast<unsigned>(r.kind),r.hours,idx(r.manual),r.env_bp,r.spirit_bp,r.injury_penalty_bp);};
    o<<"CULT1";put(s.id,s.now,s.expires,s.alive,s.warned,idx(s.realm),s.root_bp,s.foundation_bp,s.fatigue_bp,s.teacher_bp,
        s.progress_q,s.remainder[0],s.remainder[1],s.injured_until,s.cooldown_until,s.catalysts,s.spent,s.attempts,s.successes,s.failures,
        s.interrupted,s.rng.state,s.rng.inc);
    request(s.pending.cmd);put(s.pending.start,s.pending.due,s.pending.start_q,s.pending.chance_bp);request(s.last);
    return o.str();
}
Cultivator restore(std::string_view text){
    using Err=std::invalid_argument;
    // 41 unsigned decimal fields, each at most 20 digits plus its separator.
    if(!text.starts_with("CULT1")||text.size()>5+41*21)throw Err("invalid CULT1 header or size");
    text.remove_prefix(5);
    auto read=[&](U max=limit){
        if(text.size()<2||text.front()!=' '||text[1]<'0'||text[1]>'9')throw Err("invalid CULT1 field");
        text.remove_prefix(1);
        const char* const begin=text.data();
        U value=0;
        auto [end,ec]=std::from_chars(begin,begin+text.size(),value);
        if(ec!=std::errc{}||value>max||(*begin=='0'&&end!=begin+1))throw Err("invalid CULT1 number");
        text.remove_prefix(static_cast<std::size_t>(end-begin));
        return value;
    };
    auto small=[&](unsigned max){return static_cast<unsigned>(read(max));};
    auto request=[&](){
        Request r;
        r.id=read();r.kind=static_cast<Action>(small(static_cast<unsigned>(Action::seek_teacher)));
        r.hours=read(month);r.manual=static_cast<Manual>(small(idx(Manual::stillness)));
        r.env_bp=small(16000);r.spirit_bp=small(10000);r.injury_penalty_bp=small(10000);
        const bool neutral=r.manual==Manual::breath&&!r.env_bp&&!r.spirit_bp;
        bool ok=false;
        switch(r.kind){
        case Action::idle:ok=r==Request{};break;
        case Action::practice:ok=r.id&&r.hours&&r.env_bp>=6000&&r.spirit_bp>=4000&&!r.injury_penalty_bp;break;
        case Action::rest:ok=r.id&&r.hours&&neutral&&!r.injury_penalty_bp;break;
        case Action::breakthrough:ok=r.id&&r.hours==1&&neutral;break;
        case Action::seek_teacher:ok=r.id&&r.hours==6&&neutral&&!r.injury_penalty_bp;break;
        }
        if(!ok)throw Err("invalid CULT1 request");
        return r;
    };
    Cultivator s;
    s.id=read();s.now=read();s.expires=read();
    s.alive=read(1)!=0;s.warned=read(1)!=0;s.realm=static_cast<Realm>(small(idx(Realm::soul)));
    s.root_bp=small(15000);s.foundation_bp=small(10000);s.fatigue_bp=small(10000);s.teacher_bp=small(1000);
    s.progress_q=read();for(auto& rem:s.remainder)rem=read(denominator-1);
    s.injured_until=read();s.cooldown_until=read();s.catalysts=read();s.spent=read();s.attempts=read();
    s.successes=read();s.failures=read();s.interrupted=read();s.rng.state=read();s.rng.inc=read();
    auto& p=s.pending;
    p.cmd=request();p.start=read();p.due=read();p.start_q=read();p.chance_bp=small(9000);s.last=request();
    if(!text.empty()||!valid(s)||s.attempts>s.last.id)throw Err("invalid CULT1 state");
    if(p.cmd.kind==Action::idle){
        if(p.start||p.due||p.start_q||p.chance_bp)throw Err("invalid CULT1 idle state");
    } else if(p.cmd.kind==Action::practice){
        if(p.chance_bp||p.start_q>limit-24*p.cmd.hours||p.start_q>s.progress_q||
           s.progress_q-p.start_q>24*(s.now-p.start))throw Err("invalid CULT1 practice");
    } else {
        if(p.start_q!=s.progress_q)throw Err("invalid CULT1 progress");
        if(p.cmd.kind==Action::breakthrough){
            const auto i=idx(s.realm);
            if(s.now>limit-73||s.expires>limit-extensions.at(i)||s.progress_q<gates.at(i)||
               p.start<s.injured_until||p.start<s.cooldown_until||
               p.chance_bp!=chance_bp(s.foundation_bp,s.teacher_bp,p.cmd.injury_penalty_bp))
                throw Err("invalid CULT1 breakthrough");
        } else if(p.chance_bp||(p.cmd.kind==Action::seek_teacher&&s.teacher_bp>=1000))throw Err("invalid CULT1 pending state");
    }
    return s;
}
std::string_view name(Code v){
    static constexpr std::string_view n[]{"ok","dead","busy","invalid","insufficient_progress","missing_catalyst","injured","cooldown","pinnacle","duplicate","stale_id","id_conflict","teacher_unavailable"};
    return std::size_t(v)<std::size(n)?n[std::size_t(v)]:"unknown";
}
std::string_view name(Outcome v){
    static constexpr std::string_view n[]{"none","practice_done","rested","breakthrough_success","breakthrough_failed","taught","died"};
    return std::size_t(v)<std::size(n)?n[std::size_t(v)]:"unknown";
}
std::string_view name(Realm v){
    static constexpr std::string_view n[]{"mortal","qi","foundation","core","soul"};
    return std::size_t(v)<std::size(n)?n[std::size_t(v)]:"unknown";
}
}
