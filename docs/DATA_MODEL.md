# 数据模型 · 方案版本 1
**M1 实施更新**：C++ 内存模型和 WDC1 文本规范覆盖角色、生死、灵钱和预留、待办、命令回执、PRNG、事件与账本；未实现下表未来的 SQLite 存储。已接受和已拒绝的请求号都不得复用于不同载荷。见[契约](milestones/M1/KERNEL_CONTRACT.md)。

权威数据与投影分离。实体、动作、事务和事件有独立命名空间，64 位整数键在 JSON 中用十进制字符串；tick 以小时、金钱以最小灵钱单位、比率以万分计。所有会影响模拟的结算使用整数；字段越界须明确拒绝。定义 ID 形如 item.dawn_grass，重命名显示文字不改 ID。规范摘要含规则版/配置摘要，不含墙钟、UI 位置、日志文件名。
|表 / 主键|必要字段与单位|约束 / 索引|
|---|---|---|
|world_meta(world_id)|schema_version、rules_version、content_digest、seed、next_tick、next_entity_id、next_event_id|只在提交边界快照|
|rng_stream(world,stream_id)|算法版本、uint64 state、奇数 inc|按世界/实体系统分流|
|region(id)、route(id)|地形、地点 ID、资源池；端点、方向、小时、日容量、路况版本|边成本>=1；查 region 邻边|
|entity(id)、life(actor)|出生、寿终、死亡tick?、健康、特质；所在地点或在途动作|二者互斥；墓碑不复用ID|
|cultivation(actor)|境界、根骨bp、进度q、余数、精神/疲劳bp、功法、冷却期限|依赖有效功法ID；余数<10^12|
|stack(account,item,lot)|qty、reserved、品质、批次到期|0 ≤ reserved ≤ qty，先到期先出|
|ledger(tx,line)|账户、资产、delta、source/sink理由、eventId|普通转移按资产和为零；冲正另记|
|market_quote(region,item,day)|基价、目标、库存、价、缺口|按region/day；快照非成交价|
|contract(id)、escrow(id)|双方、锁定报价、最后时刻、状态、预留、settled_tx?|pending/active/settled/expired/cancelled 互斥|
|action(id)、hold(id)|actor、cmd、start、due、状态、holds、已付成本、失败码|一人同刻最多一耗时动作|
|need_goal(actor,kind)|需度、目标/期限、失败键、次数、retry_at|预算、退避上限见 NPC|
|belief(actor,fact)|值区间、地点、观测/接收时刻、来源、信心、TTL|不能直接查询远端真值|
|memory(id)、relationship(a,b)|来源事件、效价、强度、到期、关键标志；有向信任/恐惧/债|A→B 不推出 B→A|
|faction(id)、member(faction,actor)|库房/目标/领地/规约；职位、加入/退出|主宗归属最多一个，保留历史|
|encounter(id)、combatant(id,actor)|回合、先手、体魄/灵力、行动点、状态、settlement_tx?|重复结算只返回原回执|
|event(id)、event_cause(child,parent)|时刻、kind、主体/对象、区域、可见性、载荷版、去重键|parentId<childId；索引 region/tick、actor/tick|
|message(id)、command_result(client,seq)|收发者、事实、时间/TTL；载荷摘要、结果、tx|重复命令不同载荷必须报冲突|
|definitions(bundle,type,id)|定义版本、参数界限、引用、有序加载优先级|全量验证后生效，不能边解析边改世界|
人物动作指 ID 不持裸指针；死亡一次性释放未用预留，将装备转遗产账户，删除活人索引，墓碑保历史引用。库存、位置和支付必须用一个事务：例如货商预留16钱，其中12付药农、4付运方，草12→8转移给货商；再转卖4株给医馆，20钱付给货商。草与药不是同类守恒，配方显式记耗材/产出。对账见[事件流水](../design_samples/market_trace.json)。交易双方、货种、单位任一不匹配不得部分结算。
内容加载次序：类型/范围→跨表引用→世界可达性、配方零成本环→序列化规范摘要。失败保留上一套版本。派生态（UI、可见区间、路网缓存）按版本重建，不回写领域。详见[存档与IPC](systems/08_IO.md)。
