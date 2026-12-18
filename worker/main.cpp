#include "store.hpp"
#include <iostream>
#include <fstream>
#include <charconv>
#include <algorithm>
#include <random>
#include <cstdint>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#endif
using namespace asc::slice;
using asc::U;
namespace {
constexpr unsigned Limit=1u<<20;
U integer(const J&q,const char*k,U high=9007199254740991ULL){if(!q.contains(k)||!q[k].is_number_integer()||(!q[k].is_number_unsigned()&&q[k].get<int64_t>()<0)||q[k].get<U>()>high)throw Error("BAD_PAYLOAD");return q[k].get<U>();}
std::string field(const J&q,const char*k,size_t max){if(!q.contains(k)||!q[k].is_string())throw Error("BAD_PAYLOAD");auto s=q.at(k).get<std::string>();if(s.empty()||s.size()>max||std::any_of(s.begin(),s.end(),[](unsigned char c){return c<32;}))throw Error("BAD_PAYLOAD");return s;}
std::string remedy(const std::string&r){
 if(r=="BOUT_BUSY")return "切磋正在进行。先选一招、撤退或认负，再做其他事。";
 if(r=="FREIGHT_BUSY")return "这条线路已有在途订单，先处理自己的单据，或过些时辰再看货板。";
 if(r=="FREIGHT_NO_OFFER")return "此站暂不能放单。请查阅货量、买方银钱、路况和在途订单。";
 if(r=="FREIGHT_WRONG_DEST"||r=="FREIGHT_NOT_READY")return "看货单上的起讫站：去指定地点，并在期限内办理交割或退单。";
 if(r=="FREIGHT_NO_CONTRACT")return "手上没有承运中的运单；先在商路货板接单。";
 if(r=="FORGE_NO_AURA")return "当地灵脉存量不足或人物状态不合。前往有灵脉的地点或稍候再试。";
 if(r=="FORGE_NOT_READY")return "备好两份灵砂与一株药草，并先用完旧药筛。";
 if(r=="SIFT_NOT_READY")return "需要有耐久的药筛与至少两株可采药草。";
 if(r=="TALE_STALE"||r=="TALE_GONE"||r=="TALE_ENDED"||r=="TALE_MET")return "这宗求助的当事人、需要或期限已经变化。刷新闻踪；不要重复赠药。";
 if(r=="TALE_NO_HERB")return "赠药要花自己的一株晨露草。可到山河采药，或回到闻踪选择引路。";
 if(r=="TALE_BARE"||r=="TALE_BUSY")return "药圃空了，或对方此刻无法同行。可改为赠药，也可让事情自行发展。";
 if(r=="TALE_QUIET"||r=="TALE_NO_WITNESS")return "此地暂时没有可打听的求助。可去邻境，或推进游戏时间再回来。";
 if(r=="TALE_NOT_HEARD"||r=="TALE_ALREADY_HEARD")return "查看闻踪页，先当面打听；听过后可择其一相助，也可不理会。";
 if(r.rfind("RUIN_",0)==0)return "查阅当前遗迹线索、当地余量与行动所需条件。已被取走的机缘无法重复领取。";
 if(r=="TALE_TIME")return "需要有足够时辰且能自由行动，先完成当前行动或切磋。";
 if(r=="GUILD_AWAY")return "先回白露药镇，当面向药社办理。";
 if(r=="GUILD_NO_HERB"||r=="GUILD_STORE_FULL")return "捐草需要行囊有药、社库有空位。";
 if(r=="GUILD_FULL"||r=="GUILD_ALREADY"||r=="GUILD_NOT_MEMBER")return "查看现有名册、空位及自己的入社状态。";
 if(r=="GUILD_COOLDOWN"||r=="GUILD_EMPTY"||r=="GUILD_NOT_IN_NEED")return "请领需要自己没有药草、社库有库存且距上次请领至少七天。";
 if(r=="GUILD_TIME")return "世界时间已到边界，不能再办理耗时行动。";
 if(r=="FAVOR_TAKEN")return "先送达或放弃手上的驿书，再找人接信。";
 if(r=="FAVOR_WRONG_REGION")return "你还没到收信的驿站。请从舆图选择委托写明的目的地。";
 if(r=="NO_FAVOR")return "你手上没有有效驿书；请向当前区域的修士受托。";
 if(r=="FAVOR_HERBS")return "托书人要从本地封存两株药草；当地存量不足。等药草再生或到别处受托。";
 if(r=="SPAR_UNAVAILABLE")return "察看伤势和调息期限，休整后再邀约。";
 if(r=="NO_SPAR_PARTNER")return "选择同地、成年的空闲对手；也可先等几时或到邻境。";
 if(r=="NO_COMBAT")return "当前没有切磋。先找一位同意的对手。";
 if(r=="COMBAT_MOVE_UNAVAILABLE")return "此招的真气、药草或定力条件不符。改用普攻或守势。";
 if(r=="MARKET_NO_COINS")return "盘缠不足。可以采药卖给药行，或前往报价更低的地区。";
 if(r=="MARKET_NO_HERBS")return "药材不足。先采集或购买晨露草，炼一剂需要两株。";
 if(r=="MARKET_NO_ITEM")return "背包里没有这件货。先采药、买入或开炉炼制。";
 if(r=="MARKET_NO_NEED")return "此刻无需服药。丹药保留在你的背包里。";
 if(r=="MARKET_NO_STOCK")return "该药行已无现货。等到日界或去另一处药行看看。";
 if(r=="MARKET_TILL_EMPTY")return "本地药行的钱不够收购。可去邻境或稍后再来。";
 if(r=="NOT_PRESENT")return "这位修士已经离开或不在场，请从当前人物名册重新挑选。";
 if(r=="STALE_TICK"||r=="RESYNC_NEEDED")return "刷新世界快照后再提交。";
 if(r=="NO_STOCK"||r=="ROAD_CLOSED")return "资源或道路已变化，请等待再生或选择其他地点。";
 if(r.rfind("SAVE_",0)==0)return "原档未主动覆盖。请检查路径、磁盘空间，或选择上一代存档。";
 if(r.rfind("CULT_",0)==0)return "检查修为、药材、伤势和冷却时辰。";
 if(r=="NO_SAVE")return "此存档位没有可用记录，请检查档名。";
 return "检查协议版本、输入和当前角色状态后重试。";
}
struct Server {
 std::filesystem::path root;std::unique_ptr<Session> s=std::make_unique<Session>();
 U ordinal{};
 std::string nonce=std::to_string(std::random_device{}())+"_"+std::to_string(std::random_device{}());
 bool hello{},can_query{},can_cmd{},can_delta{};J records=J::object();std::deque<U> revisions;
 explicit Server(std::filesystem::path p):root(std::move(p)){}
 J reject(std::string id,std::string why){return {{"kind","Receipt"},{"requestId",id},{"status","rejected"},{"reason",why},{"solution",remedy(why)},{"latestTick",s->tick}};}
 J run(const J&q){
 std::string req;
 try{if(!q.is_object())throw Error("BAD_PAYLOAD");req=field(q,"requestId",64);auto k=field(q,"kind",20);
 if(k=="Hello"){hello=false;can_query=can_cmd=can_delta=false;if(integer(q,"major",255)!=1)throw Error("VERSION_MISMATCH");integer(q,"minor",65535);auto content=field(q,"contentId",64);if(content!="content.m10.sects1"&&content!="content.m9.ruins1"&&content!="content.m8.tales1"&&content!="content.m7.caravan1"&&content!="content.m6.play1"&&content!="content.m5.1")throw Error("CONTENT_MISMATCH");
 auto caps=q.at("capabilities");if(!caps.is_array()||caps.size()>16)throw Error("BAD_PAYLOAD");J selected=J::array();for(auto&v:caps){if(!v.is_string())throw Error("BAD_PAYLOAD");if(v=="command")can_cmd=true;else if(v=="snapshot")can_query=true;else if(v=="delta")can_delta=true;else continue;selected.push_back(v);}if(!can_cmd&&!can_query&&!can_delta)throw Error("NO_CAPABILITY");if(q.contains("sessionId"))nonce=field(q,"sessionId",64);hello=true;return {{"sessionId",nonce},{"kind","HelloAck"},{"requestId",req},{"selected","1.0"},{"capabilities",selected},{"world","slice"},{"nextTick",s->tick+1}};}
 if(!hello)throw Error("HELLO_REQUIRED");
 if(k=="Query"){if(!can_query)throw Error("NO_CAPABILITY");if(q.contains("snapshotTick")&&integer(q,"snapshotTick")!=s->tick)throw Error("RESYNC_NEEDED");return {{"kind","Snapshot"},{"requestId",req},{"snapshot",s->snapshot()}};}
 if(k=="Delta"){if(!can_delta)throw Error("NO_CAPABILITY");auto f=integer(q,"from");if(f!=s->revision&&std::find(revisions.begin(),revisions.end(),f)==revisions.end())throw Error("RESYNC_NEEDED");return {{"kind","Delta"},{"requestId",req},{"from",f},{"to",s->revision},{"snapshot",s->snapshot()}};}
 if(k!="Command")throw Error("UNKNOWN_KIND");if(!can_cmd)throw Error("NO_CAPABILITY");
 auto client=field(q,"clientId",32);if(client!="player1")throw Error("FORBIDDEN");auto seq=integer(q,"seq");if(!seq)throw Error("BAD_PAYLOAD");auto a=field(q,"action",40);auto p=q.at("payload");if(!p.is_object())throw Error("BAD_PAYLOAD");U expected=integer(q,"expectedTick");if(q.contains("actorId")&&q["actorId"]!="1"&&q["actorId"]!=1)throw Error("FORBIDDEN");
 auto sig=asc::sha256(J::array({expected,a,p,q.value("expectedRevision",J(nullptr))}).dump());auto key=nonce+":"+std::to_string(seq);
 if(records.contains(key)){auto &old=records.at(key);if(old.at(0)!=sig)throw Error("ID_CONFLICT");if(old.at(1).is_null())throw Error("RESULT_EXPIRED");auto replay=old.at(1);replay["requestId"]=req;return replay;}
 auto commit=[&](J &r,const J& result){r[key]=J::array({sig,result,++ordinal});if(ordinal>128){for(auto& v:r)if(!v[1].is_null()&&v[2].get<U>()+128<ordinal)v[1]=nullptr;}};
 if(expected!=s->tick||(q.contains("expectedRevision")&&integer(q,"expectedRevision")!=s->revision)){auto r=reject(req,"STALE_TICK");commit(records,r);return r;}
 bool migrated=false,previous=false;auto old_revision=s->revision;
 try{
 if(a=="NewGame"){auto seed=integer(p,"seed",4294967295ULL);std::string name=p.contains("name")?field(p,"name",96):"无名散修";size_t chars=0;for(unsigned char c:name)if((c&0xc0)!=0x80)++chars;if(chars<1||chars>24)throw Error("BAD_PAYLOAD");s=std::make_unique<Session>(seed,name);records=J::object();revisions.clear();}
 else if(a=="Save"){auto slot=field(p,"slotId",32);J r={{"kind","Result"},{"requestId",req},{"status","committed"},{"tx",seq},{"snapshot",s->snapshot()},{"slot",slot}};auto augmented=records;commit(augmented,r);asc::store::save(root,slot,*s,augmented);records=std::move(augmented);return r;}
 else if(a=="Load"){auto slot=field(p,"slotId",32);if(p.contains("previous")&&!p.at("previous").is_boolean())throw Error("BAD_PAYLOAD");auto state=asc::store::load(root,slot,p.value("previous",false));previous=state.previous;migrated=state.migrated;if(migrated)asc::store::save(root,slot,*state.session,state.receipts,true);s=std::move(state.session);records=std::move(state.receipts);for(auto& v:records)ordinal=std::max(ordinal,v.at(2).get<U>());revisions.clear();}
 else {s->action(a,p);revisions.push_back(old_revision);if(revisions.size()>512)revisions.pop_front();}
 J r={{"kind","Result"},{"requestId",req},{"status","committed"},{"tx",seq},{"snapshot",s->snapshot()},{"migrated",migrated},{"previous",previous}};commit(records,r);return r;
 }catch(const Error&e){auto r=reject(req,e.what());if(a!="Load"&&a!="Save")commit(records,r);return r;}
 }catch(const Error&e){return reject(req,e.what());}catch(const std::exception&){return reject(req,"BAD_PAYLOAD");}
 }
};
void writeframe(const J&x){auto b=x.dump();if(b.size()>Limit)throw Error("RESPONSE_LIMIT");char t[4];for(int i=0;i<4;++i)t[i]=char((b.size()>>(8*(3-i)))&255);std::cout.write(t,4).write(b.data(),std::streamsize(b.size())).flush();}
U parse(const char*v,U limit){U n=0;auto end=v+std::char_traits<char>::length(v);auto r=std::from_chars(v,end,n);if(r.ec!=std::errc{}||r.ptr!=end||n>limit)throw Error("BAD_NUMBER");return n;}
}
int main(int argc,char**argv){try{
#ifdef _WIN32
 // Preserve Unicode profile paths when the system ANSI code page is not UTF-8.
 int count=0;
 auto wide=CommandLineToArgvW(GetCommandLineW(),&count);
 if(!wide || count!=argc)return 2;
 std::vector<std::string> args(argc);
 for(int i=0;i<argc;++i){
  auto value=std::filesystem::path(wide[i]).u8string();
  args[i].assign(value.begin(),value.end());
  argv[i]=args[i].data();
 }
 LocalFree(wide);
#endif
 if(argc==4&&std::string(argv[1])=="--bench"){Session s(parse(argv[2],4294967295ULL));auto years=parse(argv[3],1024);for(unsigned y=1;y<=years;++y){s.advance(asc::cult::year);std::cout<<s.annual(y).dump()<<std::endl;}return 0;}
 if(argc==4&&std::string(argv[1])=="--audit-slot"){auto state=asc::store::load(std::filesystem::u8path(argv[2]),argv[3]);Session replay(state.session->seed,state.session->player_name);replay.sectsEpoch=state.session->sectsEpoch;replay.ruinsEpoch=state.session->ruinsEpoch;replay.talesEpoch=state.session->talesEpoch;replay.marketEpoch=state.session->marketEpoch;replay.expansionEpoch=state.session->expansionEpoch;for(auto&c:state.session->journal)replay.action(c.at("action").get<std::string>(),c.at("payload"));auto h=replay.hash();if(h!=state.session->hash()||replay.revision!=state.session->revision||replay.paused!=state.session->paused)throw Error("SAVE_DIVERGENCE");std::cout<<J{{"tick",replay.tick},{"hash",h},{"journalEntries",replay.revision},{"match",true}}.dump()<<"\n";return 0;}
 if(argc!=3||std::string(argv[1])!="--data-dir"){std::cerr<<"sim-worker --data-dir DIR | --bench SEED YEARS | --audit-slot DIR SLOT\n";return 2;}
#ifdef _WIN32
 _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
 Server server(std::filesystem::u8path(argv[2]));for(;;){unsigned char h[4]{};std::cin.read(reinterpret_cast<char*>(h),4);if(!std::cin.gcount())return 0;if(std::cin.gcount()!=4)return 3;unsigned n=(unsigned(h[0])<<24)|(unsigned(h[1])<<16)|(unsigned(h[2])<<8)|h[3];if(n>Limit||n==0){writeframe(server.reject("",n?"FRAME_TOO_LARGE":"BAD_FRAME"));return 3;}std::string body(n,0);std::cin.read(body.data(),n);if(unsigned(std::cin.gcount())!=n)return 3;
 try{J v=J::parse(body,[](int depth,J::parse_event_t,const J&){if(depth>40)throw Error("BAD_FRAME");return true;});writeframe(server.run(v));}catch(...){writeframe(server.reject("","BAD_JSON"));}}
 }catch(std::exception const&e){std::cerr<<e.what()<<"\n";return 2;}}
