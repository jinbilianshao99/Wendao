#include "ascension/kernel.hpp"
#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <locale>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

using asc::U;
namespace {
constexpr U max_hours=1000000, max_probes=10000;
struct Frame {std::vector<asc::Command> cmds; U observations{}, pauses{};};
struct Script {U seed{},hours{};std::vector<asc::GenesisActor> genesis;std::map<U,Frame> frames;};
[[noreturn]] void bad(const char* s){throw std::invalid_argument(s);}
U num(std::string_view s){
    U n{};auto [p,e]=std::from_chars(s.data(),s.data()+s.size(),n);
    if(e!=std::errc{}||p!=s.data()+s.size()||s.empty())bad("expected unsigned decimal integer");
    return n;
}
U hours(std::string_view s){auto n=num(s);if(n>max_hours)bad("hour limit is 1000000");return n;}
std::vector<std::string> words(std::string s){
    if(auto k=s.find('#');k!=s.npos)s.erase(k);
    std::istringstream in(s);in.imbue(std::locale::classic());std::vector<std::string> w;
    for(std::string t;in>>t;)w.push_back(t);
    return w;
}
Script load(const std::filesystem::path& path){
    std::ifstream in(path,std::ios::binary|std::ios::ate);if(!in)bad("cannot open replay file");
    const auto size=in.tellg();if(size<0||size>1024*1024)bad("file exceeds 1 MiB or not seekable");
    in.seekg(0);std::string bytes(static_cast<std::size_t>(size),'\0');
    if(size&&!in.read(bytes.data(),static_cast<std::streamsize>(size)))bad("read failed");
    if(bytes.find('\0')!=std::string::npos)bad("NUL in replay");
    std::istringstream body(bytes);std::string line;unsigned line_no=0,section=0;U probes=0;Script s;
    try{
        while(std::getline(body,line)){
            ++line_no;if(line.size()>4096)bad("line longer than 4096 bytes");
            auto w=words(line);if(w.empty())continue;
            if(!section){if(w!=std::vector<std::string>{"ASCENSION-REPLAY","1"})bad("expected ASCENSION-REPLAY 1");++section;continue;}
            if(section==1){if(w.size()!=2||w[0]!="seed")bad("expected seed NUMBER");s.seed=num(w[1]);++section;continue;}
            if(section==3)bad("content after end");
            if(w[0]=="end"&&w.size()==2){s.hours=hours(w[1]);++section;continue;}
            if(w[0]=="entity"&&w.size()==4){
                if(!s.frames.empty()||s.genesis.size()>=8192)bad("entity declarations must precede timeline; limit 8192");
                s.genesis.push_back({num(w[1]),num(w[2]),num(w[3])});continue;
            }
            if(w[0]=="observe"&&w.size()==3){auto count=num(w[2]);if(!count||count>max_probes-probes)bad("observation budget exceeded");probes+=count;s.frames[hours(w[1])].observations+=count;continue;}
            if(w[0]=="pause"&&w.size()==2){++s.frames[hours(w[1])].pauses;continue;}
            // at DISPATCH EXPECTED CLIENT SEQ ACTOR pay TARGET AMOUNT | retreat HOURS
            if(w[0]!="at"||(w.size()!=8&&w.size()!=9))bad("invalid command record/arity");
            auto delivery=hours(w[1]);asc::Command c{num(w[2]),num(w[3]),num(w[4]),num(w[5]),{},0,0,0};
            if(w[6]=="pay"&&w.size()==9){c.kind=asc::Kind::pay;c.target=num(w[7]);c.amount=num(w[8]);c.duration=1;}
            else if(w[6]=="retreat"&&w.size()==8){c.kind=asc::Kind::retreat;c.duration=num(w[7]);}
            else bad("unknown action or mismatched arguments");
            auto& q=s.frames[delivery].cmds;if(q.size()>=128)bad("max 128 commands per boundary");
            q.push_back(c);
        }
        if(section!=3)bad("missing end");
        if(!s.frames.empty()&&s.frames.rbegin()->first>=s.hours)bad("dispatch must be before end");
    }catch(const std::invalid_argument& e){throw std::invalid_argument("line "+std::to_string(line_no)+": "+e.what());}
    return s;
}
struct Options{bool events{},canonical{};};
int run(const Script& script,Options op){
    asc::World world=script.genesis.empty()?asc::World(script.seed):asc::World(script.seed,script.genesis);
    asc::ClockGate gate(world);U count_q=0,count_pause=0,n_ok=0,n_bad=0;
    auto next=script.frames.begin();
    for(U t=0;t<script.hours;t++){
        const Frame* f=nullptr;if(next!=script.frames.end()&&next->first==t){f=&next->second;++next;}
        if(f){
            for(U i=0;i<f->observations;i++){(void)world.digest();++count_q;}
            // A pause has no engine step or wall time. Resume means continuing this script.
            for(U i=0;i<f->pauses;++i){gate.pause();if(gate.advance())throw std::logic_error("paused clock advanced");gate.resume();++count_pause;}
        }
        auto replies=(f?gate.advance(f->cmds):gate.advance()).value();
        for(const auto& [c,r]:replies){
            if(r.accepted)++n_ok;else ++n_bad;
            if(op.events)std::cout<<"{\"type\":\"receipt\",\"tick\":\""<<t<<"\",\"client\":\""<<c.client<<"\",\"seq\":\""<<c.seq
             <<"\",\"code\":\""<<r.code<<"\",\"action\":\""<<r.action<<"\",\"event\":\""<<r.event<<"\"}\n";
        }
    }
    if(!world.valid()){std::cerr<<"invariant check failed\n";return 3;}
    if(op.canonical){std::cout<<world.canonical();return 0;}
    if(op.events){
        for(auto const& e:world.events())
            std::cout<<"{\"type\":\"event\",\"id\":\""<<e.id<<"\",\"tick\":\""<<e.tick<<"\",\"kind\":\""<<e.kind
             <<"\",\"actor\":\""<<e.actor<<"\",\"other\":\""<<e.other<<"\",\"parent\":\""<<e.parent
             <<"\",\"amount\":\""<<e.amount<<"\",\"action\":\""<<e.action<<"\"}\n";
        for(auto const& [id,a]:world.actors())
            std::cout<<"{\"type\":\"entity\",\"id\":\""<<id<<"\",\"alive\":"<<(a.alive()?"true":"false")
             <<",\"balance\":\""<<a.balance<<"\",\"estate\":\""<<a.estate<<"\",\"reserved\":\""<<a.reserved<<"\",\"focus\":\""<<a.focus<<"\"}\n";
    }
    std::cout<<"{\"type\":\"summary\",\"rules\":\"m1.1\",\"seed\":\""<<script.seed<<"\",\"nextTick\":\""<<world.tick()
      <<"\",\"events\":"<<world.events().size()<<",\"acceptedReceipts\":"<<n_ok<<",\"rejectedReceipts\":"<<n_bad
      <<",\"queries\":"<<count_q<<",\"pauses\":"<<count_pause<<",\"sha256\":\""<<world.digest()<<"\"}\n";
    return 0;
}
void help(){std::cout<<"sim-cli 0.1.0 | Wendao Cangsheng M1\n"
 "  sim-cli run --seed U64 --hours N [--events | --canonical]\n"
 "  sim-cli replay PATH [--events | --canonical]\n"
 "  sim-cli --version | --help\n";}
}
int main(int argc,char** argv){
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY); // canonical bytes use LF on both platforms
#endif
    std::locale::global(std::locale::classic());
    try{
        if(argc==2&&std::string_view(argv[1])=="--version"){std::cout<<"0.1.0\n";return 0;}
        if(argc==2&&std::string_view(argv[1])=="--help"){help();return 0;}
        if(argc<2)bad("missing subcommand; see --help");
        std::string_view mode=argv[1];bool replay=mode=="replay";if(!replay&&mode!="run")bad("unknown subcommand; see --help");
        if(replay&&argc<3)bad("replay needs a path");
        Script s;Options op;bool seed=false,length=false;
        for(int i=replay?3:2;i<argc;i++){std::string_view a=argv[i];
            if(a=="--events"&&!op.events)op.events=true;
            else if(a=="--canonical"&&!op.canonical)op.canonical=true;
            else if(!replay&&a=="--seed"&&!seed&&i+1<argc){seed=true;s.seed=num(argv[++i]);}
            else if(!replay&&a=="--hours"&&!length&&i+1<argc){length=true;s.hours=hours(argv[++i]);}
            else bad("unknown, duplicate or incomplete option");
        }
        if(op.events&&op.canonical)bad("choose one output format");
        if(replay)s=load(argv[2]);else if(!seed||!length)bad("run needs --seed and --hours");
        return run(s,op);
    }catch(const std::invalid_argument& e){std::cerr<<"sim-cli: "<<e.what()<<'\n';return 2;}
     catch(const std::exception& e){std::cerr<<"sim-cli: "<<e.what()<<'\n';return 3;}
}
