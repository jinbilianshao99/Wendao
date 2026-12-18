#include "ascension/slice.hpp"
#include <algorithm>
#include <array>
#include <limits>

namespace asc::slice {
namespace {
constexpr int cap = 24, spirit_cap = 6;
enum class Stance { strike, guard, art, relic, flee, yield };
struct Move { Stance v; const char* key; const char* label; const char* tip; };
constexpr Move moves[] = {
    {Stance::strike,"strike","拂云指","出手快；命中可打断叠浪式；被守势化去大半。"},
    {Stance::guard,"guard","抱元守一","先结印，至多回二息；克拂云指，不防叠浪式。"},
    {Stance::art,"art","叠浪式","耗二息，破守势；吟诀时若被拂云指击中则中断。"},
    {Stance::relic,"relic","照苔盏","以一株晨露草催动法宝，先恢复十二定力；不超过上限。"},
    {Stance::flee,"flee","脱身","尝试先行退出场地；失败会吃到对手本轮招式。"},
    {Stance::yield,"yield","收礼认负","双方立即收式，不再受击；不算胜场。"}
};
const Move& spec(Stance s){return moves[static_cast<unsigned>(s)];}
const char* temperament(const Citizen& n){return n.mind.personality.cautious?"守中":n.mind.personality.short_sighted?"取快":"重术";}
std::string name_of(U id) {
    static constexpr const char* family[]{"林","沈","谢","叶","陆","许","程","周"};
    return std::string(family[id%8])+"修士"+std::to_string(id);
}
int endurance(const Citizen& n){return 42+int(n.c.realm)*5+int(n.c.foundation_bp)/2500;}
int speed(const Citizen& n){return 8+int(n.c.root_bp)/2200+int(n.c.realm)*2;}
int flee_bp(const Session&s,const Citizen& n){
    const auto* r=s.terrain.region(static_cast<map::Id>(s.player.region));
    const int terrain=r && r->terrain==map::Terrain::forest?800:r && r->terrain==map::Terrain::marsh?-500:0;
    return std::clamp(6500+250*(speed(s.player)-speed(n))+terrain,1500,9000);
}
bool eligible(const Session&s,const Citizen& n){
    // A duel reserves at most 24 hours of a concrete local adult's free time.
    // Never pull an NPC off a committed journey, practice, or an imminent decision.
    return n.region==s.player.region && n.c.alive && !n.passage &&
        n.c.expires>s.tick && n.c.injured_until<=s.tick && n.due>s.tick+cap &&
        n.c.pending.cmd.kind==cult::Action::idle && n.bornTick<=s.tick &&
        n.genesisAgeHours+(s.tick-n.bornTick)>=12*cult::year;
}
const Citizen* opponent(const Session&s){
    auto i=s.byid.find(s.combat.value("opponent",U{}));
    return i==s.byid.end()?nullptr:&s.people.at(i->second);
}
U word(const J& j,const char* key,U lo=0,U hi=std::numeric_limits<U>::max()){
    const auto it=j.find(key);
    if(it==j.end()||!it->is_number_integer()||
        (!it->is_number_unsigned()&&it->get<std::int64_t>()<0))throw Error("BAD_COMBAT_STATE");
    const U n=it->get<U>();if(n<lo||n>hi)throw Error("BAD_COMBAT_STATE");return n;
}
U draw(const Session& s,U side,U purpose){
    // Stateless counter-based encounter substream; snapshots never consume entropy.
    const U event=s.combat.at("event").get<U>(),round=s.combat.at("round").get<U>();
    return mix(s.seed ^ mix(event) ^ mix((round<<8)|(side<<4)|purpose));
}
Stance choose(const Session&s,const Citizen& npc){
    const auto& j=s.combat; const int qi=j.at("enemySpirit"),hp=j.at("enemyHp");
    if(npc.c.catalysts && hp+12<=endurance(npc) && hp<endurance(npc)/2) return Stance::relic;
    const int p=int(draw(s,1,1)%100); const bool cautious=npc.mind.personality.cautious;
    if(qi<2 && (p<65 || hp<10))return Stance::guard;
    if(qi>=2 && p<(npc.mind.personality.short_sighted?26:42))return Stance::art;
    if(p>=(cautious?63:80))return Stance::guard;
    return Stance::strike;
}
bool legal(Stance m,int qi,U herbs,int hp,int max_hp){
    return (m!=Stance::art||qi>=2)&&(m!=Stance::relic||(herbs && hp<max_hp));
}
const char* forecast(Stance s){
    switch(s){case Stance::strike:return "对手指尖凝光，拂云指将至。可抱元消力。";
    case Stance::guard:return "对手沉肩结印，准备回息。叠浪式能破守。";
    case Stance::art:return "地面泛起水纹，对手正吟叠浪诀。拂云指命中可打断。";
    case Stance::relic:return "对手举起照苔盏，准备以晨露草恢复定力。";
    default:return "";}
}
bool allowed_player(const Session&s) {
    return s.player.c.alive && s.player.c.injured_until<=s.tick && s.player.c.pending.cmd.kind==cult::Action::idle &&
        s.tick >= s.combat.value("availableAt",U{}) && s.tick<=cult::year*1024-cap;
}
struct Side { Citizen& actor; Stance move; int hp,spirit; bool interrupted{}; const char* title; };
} // anonymous

J Session::combat_view()const {
    const bool active=combat.value("active",false);
    J list=J::array();
    if(!active && allowed_player(*this))for(const auto& n:people)if(eligible(*this,n))
        list.push_back({{"id",n.id},{"name",name_of(n.id)},{"hp",endurance(n)},{"style",temperament(n)}});
    J out={{"active",active},{"canChallenge",!list.empty()},{"opponents",std::move(list)},{"wins",combat.value("wins",U{})},
        {"finished",combat.value("finished",U{})},{"lastResult",combat.value("lastResult",std::string{})},
        {"availableAt",combat.value("availableAt",U{})},
        {"risk","自愿论道，不赌身家。每回合一时辰；定力归零者调息十二时辰。任何回合可认负；照苔盏每次消耗一株真草。"}};
    if(!active){
        out["reason"]=!player.c.alive?"已寿终，仅可旁观。":player.c.injured_until>tick?"伤势未愈，可先歇息。":
            combat.value("availableAt",U{})>tick?"刚结束论道，稍作休整再邀约。":!out["canChallenge"].get<bool>()?"暂无能留出一日的本地成年修士，不妨去别处或过些时辰再来。":"";
        return out;
    }
    const auto* n=opponent(*this);if(!n)throw Error("BAD_COMBAT_STATE");
    for(auto key:{"round","hp","enemyHp","spirit","enemySpirit","lastMove"})out[key]=combat.at(key);
    out["enemy"]=name_of(n->id);out["opponent"]=n->id;out["maxHp"]=endurance(player);out["enemyMaxHp"]=endurance(*n);
    out["relics"]=player.c.catalysts;out["intent"]=forecast(choose(*this,*n));out["fleeBp"]=flee_bp(*this,*n);
    J actions=J::array();
    for(const auto& a:moves)actions.push_back({{"id",a.key},{"label",a.label},{"tip",a.tip},
        {"enabled",legal(a.v,out["spirit"].get<int>(),player.c.catalysts,out["hp"].get<int>(),endurance(player))}});
    out["moves"]=std::move(actions);return out;
}

void Session::combat_action(const std::string& cmd,const J& p) {
    if(!p.is_object())throw Error("BAD_PAYLOAD");
    const bool active=combat.value("active",false);
    if(cmd=="Challenge"){
        if(active)throw Error("COMBAT_ACTIVE");
        if(!allowed_player(*this))throw Error("SPAR_UNAVAILABLE");
        if(p.size()>(p.contains("npc")?1u:0u))throw Error("BAD_PAYLOAD");
        const Citizen* n=nullptr;
        if(p.contains("npc")){
            if(!p.at("npc").is_number_integer()||(!p.at("npc").is_number_unsigned() && p.at("npc").get<std::int64_t>()<2))throw Error("BAD_PAYLOAD");
            auto i=byid.find(p.at("npc").get<U>());
            if(i!=byid.end() && eligible(*this,people.at(i->second)))n=&people.at(i->second);
        }else for(const auto& c:people)if(eligible(*this,c)){n=&c;break;}
        if(!n)throw Error("NO_SPAR_PARTNER");
        const U finished=combat.value("finished",U{}), wins=combat.value("wins",U{});
        const auto last=combat.value("lastResult",std::string{});
        note(player.region,"你与"+name_of(n->id)+"相约论道。石台以定力分高下，双方可以随时收式。");
        combat={{"active",true},{"event",serial},{"start",tick},{"opponent",n->id},{"round",1},{"hp",endurance(player)},
            {"enemyHp",endurance(*n)},{"spirit",4},{"enemySpirit",4},{"lastMove","双方入场，先观对手气象。"},
            {"wins",wins},{"finished",finished},{"lastResult",last},{"availableAt",0}};
        return;
    }
    if(cmd!="CombatTurn")throw Error("UNKNOWN_ACTION");
    if(!active)throw Error("NO_COMBAT");
    if(p.size()!=1||!p.contains("move")||!p.at("move").is_string())throw Error("BAD_PAYLOAD");
    const auto key=p.at("move").get<std::string>();auto it=std::find_if(std::begin(moves),std::end(moves),[&](const auto&a){return a.key==key;});
    if(it==std::end(moves))throw Error("BAD_COMBAT_MOVE");
    const Stance m=it->v;
    const int hp=combat.at("hp"),spirit=combat.at("spirit");
    if(!legal(m,spirit,player.c.catalysts,hp,endurance(player)))throw Error("COMBAT_MOVE_UNAVAILABLE");
    const U event=combat.at("event").get<U>(),id=combat.at("opponent").get<U>();
    const auto* old=opponent(*this);if(!old)throw Error("BAD_COMBAT_STATE");
    const Stance em=choose(*this,*old);
    advance(1); // death phase and the rest of the world run before either move commits.
    auto& npc=people.at(byid.at(id)); // a birth may have reallocated the resident list
    const U finished=combat.at("finished").get<U>(), wins=combat.at("wins").get<U>();
    auto settle=[&](const char* code,std::string text){
        const bool won=std::string_view(code)=="win",lost=std::string_view(code)=="loss";
        if(player.c.alive && npc.c.alive){
            player.c.fatigue_bp=std::min(10000u,player.c.fatigue_bp+250);
            npc.c.fatigue_bp=std::min(10000u,npc.c.fatigue_bp+250);
            if(won||lost){auto& strained=won?npc:player;
                strained.c.injured_until=std::max(strained.c.injured_until,tick+12);
                text+=won?" 对方需要十二时辰调息。":" 你需要十二时辰调息。";}
        }
        note(player.region,text,event);
        if(won||lost||std::string_view(code)=="draw")imprint(player,npc,serial);
        combat={{"active",false},{"wins",wins+unsigned(won)},{"finished",finished+1},{"lastResult",std::move(text)},
            {"lastCode",code},{"availableAt",tick+6}};
    };
    if(!player.c.alive||!npc.c.alive||player.region!=npc.region){settle("cancel","因故中止论道，未判胜负。");return;}
    if(m==Stance::yield){settle("yield","你拱手认负，对方收式，双方都不再受击。");return;}
    if(m==Stance::flee && int(draw(*this,0,2)%10000)<flee_bp(*this,npc)){settle("flee","你趁气机转换离开石台，仍在本地，论道结束。");return;}
    Side a{player,m,hp,spirit,false,"你"},b{npc,em,combat.at("enemyHp").get<int>(),combat.at("enemySpirit").get<int>(),false,"对手"};
    std::string detail="第"+std::to_string(combat.at("round").get<int>())+"合：";
    auto prepare=[&](Side& f){
        if(f.move==Stance::guard){f.spirit=std::min(spirit_cap,f.spirit+2);detail+=std::string(f.title)+"抱元回息。";}
        if(f.move==Stance::art)f.spirit-=2; // even an interrupted incantation has a price.
        if(f.move==Stance::relic){--f.actor.c.catalysts;const auto rec=std::min(12,endurance(f.actor)-f.hp);f.hp+=rec;
            detail+=std::string(f.title)+"以一株晨露草点盏，恢复"+std::to_string(rec)+"定力。";}
        if(f.move==Stance::flee)detail+="你未能脱身。";
    };prepare(a);prepare(b);
    auto attack=[&](Side& f,Side& target,U side){
        if(f.hp<=0||target.hp<=0||f.interrupted||(f.move!=Stance::strike&&f.move!=Stance::art))return;
        const bool art=f.move==Stance::art;
        const bool hit=(draw(*this,side,3)%100)<(art?89u:95u);
        if(!hit){detail+=std::string(f.title)+spec(f.move).label+"落空。";return;}
        int force=(art?12:8)+int(f.actor.c.realm)*2+int(draw(*this,side,4)%3);
        if(target.move==Stance::guard&&!art)force=(force+3)/4;
        const int damage=std::min(target.hp,force);target.hp-=damage;
        detail+=std::string(f.title)+spec(f.move).label+"使对方定力 −"+std::to_string(damage)+"。";
        if(!art&&target.move==Stance::art){target.interrupted=true;detail+="叠浪未成。";}
    };
    const auto priority=[](const Side&f){return (f.move==Stance::strike?100:0)+speed(f.actor);};
    if(priority(a)>priority(b)||(priority(a)==priority(b)&&a.actor.id<b.actor.id)){attack(a,b,0);attack(b,a,1);}
    else{attack(b,a,1);attack(a,b,0);}
    if(a.hp==0||b.hp==0){settle(b.hp==0?"win":"loss",detail+(b.hp==0?" 你胜了这场论道。":" 你的定力已尽，此局落败。"));return;}
    if(combat.at("round").get<int>()==cap){settle("draw",detail+" 二十四合已满，双方约平。");return;}
    note(player.region,detail,event);
    combat["round"]=combat.at("round").get<int>()+1;combat["hp"]=a.hp;combat["enemyHp"]=b.hp;
    combat["spirit"]=a.spirit;combat["enemySpirit"]=b.spirit;combat["lastMove"]=std::move(detail);
}

void Session::combat_check()const {
    if(!combat.is_object())throw Error("BAD_COMBAT_STATE");
    if(combat.empty())return; // unchanged M5
    auto bad=[](){throw Error("BAD_COMBAT_STATE");};
    if(!combat.contains("active")||!combat.at("active").is_boolean()||
       !combat.contains("lastResult")||!combat.at("lastResult").is_string()||
       combat.at("lastResult").get_ref<const std::string&>().size()>2048)bad();
    const U fin=word(combat,"finished",0,revision+1),win=word(combat,"wins",0,fin);
    (void)win;
    word(combat,"availableAt",0,cult::year*1024+6);
    if(!combat.at("active").get<bool>()){
        if(combat.size()!=6||fin==0||!combat.contains("lastCode")||!combat.at("lastCode").is_string())bad();
        const auto code=combat.at("lastCode").get<std::string>();
        if(code!="flee"&&code!="yield"&&code!="win"&&code!="loss"&&code!="draw"&&code!="cancel")bad();
        return;
    }
    const U round=word(combat,"round",1,cap), start=word(combat,"start",0,tick);
    const U fight=word(combat,"event",1,serial);(void)fight;word(combat,"opponent",2,next_id-1);
    if(combat.size()!=14 || !combat.contains("lastMove")||!combat.at("lastMove").is_string()||
       combat.at("lastMove").get_ref<const std::string&>().size()>2048||tick-start!=round-1)bad();
    const auto* n=opponent(*this);
    if(!n||!n->c.alive||!player.c.alive||n->region!=player.region||n->due<=start+cap)bad();
    word(combat,"hp",1,endurance(player));word(combat,"enemyHp",1,endurance(*n));
    word(combat,"spirit",0,spirit_cap);word(combat,"enemySpirit",0,spirit_cap);
}
} // namespace asc::slice
