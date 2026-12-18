# 协议与档案恢复（M5）
启动 `sim-worker --data-dir <专用存档目录>`。stdin/stdout 是连续帧，每帧=4字节无符号大端长度 + UTF‑8 JSON，不超过1 MiB；stderr 给诊断，不得合流。无头游戏与桌面共享领域模型。拒绝返回 Receipt/rejected、reason、solution、latestTick；成功命令同步提交，返回 Result/committed、tx 和对应快照。Result 是已落定结果，不表示“收到但还没执行”。
```json
{"kind":"Hello","requestId":"h","major":1,"minor":0,"capabilities":["snapshot","command","delta"],"contentId":"content.m5.1"}
{"kind":"Query","requestId":"view"}
{"kind":"Command","requestId":"start","clientId":"player1","seq":1,"expectedTick":0,"action":"NewGame","payload":{"seed":101,"name":"云游子"}}
{"kind":"Command","requestId":"c","clientId":"player1","seq":2,"expectedTick":0,"action":"Cultivate","payload":{"hours":6,"manual":"breath"}}
```
以上是四个 JSON 对象，不是可直接管道输入的 JSONL。读取一个回复后才发下一条。可用 Learn/Interact(npc)、Move(to)、Gather、Work、Cultivate(hours,manual)、Rest(hours)、Breakthrough、Pause(paused)、Advance(hours)、Save/Load(slotId)。Query 可带 snapshotTick；错过版本发最新完整 Query。Delta(from) 是按需拉取的可重建投影，当前采用完整投影作为差分替代，不是推送增量；保留 512 个最近 world revision，过期会拒绝并要求重取。
- Hello 可选 sessionId，默认每个新 worker 生成独立的非游戏命名空间。命令幂等键为会话+序号，若同键换载荷则 ID_CONFLICT。最近 128 左右的结果支持原回执，过旧仍防重放但需重取视图。不要把重试改成新的 seq，除非确定上笔命令的结局。协议仅本机固定管道，不是面向不可信网络的服务。
- 档名不是任意路径。slot.current 指向最近两代 N 与 N−1，对应 slot.N.sqlite；引擎先写全新 SQLite、提交/校验/同步，再原子替换 current，最后清理更旧代。备份时退出进程，复制完整存档目录。不要把 .tmp 当成成功存档。占用、空间不足应另存而非强制清理旧档。
- M1 没有发布 SQLite 存档格式。本次 v1 迁移验收使用由真实档生成、缺少 lastObservedTick 列的 v1 结构夹具，不表示曾有商业历史存档。读旧版 v1 在不改旧文件的前提下写出 v2，新字段 lastObservedTick 缺失记“未知”；损坏/不认识的版本/内容拒绝。需要退一代显式传 Load payload {slotId,previous:true}。普通读档在临时 Session 反序列化权威数据、重建派生队列和索引，做引用/人口/账本校验，重新编码并验证摘要，全部成功后才切换。出现疑问时退出游戏，再用 sim-worker --audit-slot DIR SLOT 对原始日志独立重演并比较恢复结果；它只读取档案，不推进或保存。
