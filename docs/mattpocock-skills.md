# mattpocock-skills 使用指南

> 本文基于在 ThreadPool 项目中实际使用 mattpocock-skills(插件 `mattpocock-skills` v1.2.0)的经验整理,是工作流速查手册。仓库约定见 `docs/agents/issue-tracker.md` 与 `docs/agents/domain.md`。

## 0. 这套技能是什么

- 一套插件式**工程工作流**技能,以斜杠命令调用(`/mattpocock-skills:<name>`)。
- 它**不"懂"代码库**,而是**读仓库文档落地约定**并编排工程活动(问决策、拆票、测、审)。
- 核心哲学:
  - **HITL(人在环)vs AFK(自主)**:HITL ticket 必须真人对谈,agent 绝不替人拍板;AFK 由 agent 独立驱动。
  - **一次会话解决一个 ticket**(research 除外;用户显式授权可连续做)。
  - **大而模糊才建图**(wayfinder);小而清楚走小任务链路。
  - **技能与仓库文档的分工:一读一写,`CLAUDE.md` 指路。** 这套技能不"懂"代码,靠读仓库文档落地约定 —— 读什么、写在哪,由两份 `docs/agents/` 契约规定:
    - **`docs/agents/domain.md` —— 管读**(技能探索代码库前的输入约定):先读根目录 `CONTEXT.md`(词汇表)与 `docs/adr/`(决策史);输出命名用词汇表术语,与既有 ADR 冲突要**显式标注**而非静默推翻;缺这些文件时**静默跳过**,不主动建议创建(留给 `/domain-modeling` 惰性补)。本仓库是单上下文布局:根目录一个 `CONTEXT.md` + `docs/adr/`(**`CONTEXT.md` 目前尚不存在**,按约定缺则静默、留给 `/domain-modeling` 惰性建;`docs/adr/` 已有 ADR-0001)。
    - **`docs/agents/issue-tracker.md` —— 管写**(issue/spec 落盘约定):一功能一目录 `.scratch/<feature-slug>/`,spec 为 `spec.md`,票为 `issues/NN-<slug>.md` **一票一文件**,`Status:` 记状态机,`Blocked by:` 记依赖边,frontier/claim/resolve 操作见 wayfinder。wayfinder 的 map + 子票同走这份约定。
    - **`CLAUDE.md`** —— 入口指针:把这两份契约指给 agent(§8 的"让技能熟悉仓库"即补 `CONTEXT.md` + `docs/adr/` + 指针)。
    - **机制**:技能是**指令模板**、不是"读者"——被调用时把对应 `SKILL.md` 的指令加载进 agent 上下文,再由 agent 去读指令点名的文件。**大多数技能不直接读** `docs/agents/*.md`,而是直接读其约定产物(`CONTEXT.md` / `docs/adr/` / `.scratch/` 下的 map/spec/issues);真正**每会话必读**的只有 `CLAUDE.md`(作为项目指令自动注入上下文)。

## 1. 高频技能清单(日常就这几把)

> **一句话**:日常高频就三个 —— `grilling`(定需求)→ `tdd`(实现)→ `code-review`(验收)。不知道用哪个时问 `ask-matt`,其余全部按需触发。

### 核心三件套(每次改动都用 = 最小闭环)

| Skill | 时机 | 干什么 |
|---|---|---|
| `grilling` / `grill-me` | **每次改动前** | 一次一问审计划/决策,对齐需求。README:Use them _every_ time you want to make a change |
| `tdd` | 实现时 | 红-绿-重构,测试先行,给 agent 一致反馈回路 |
| `code-review` | 交付前 | 双轴(规范 + 需求)审改动,需 git fixed point |

### 按需高频

| Skill | 时机 |
|---|---|
| `diagnosing-bugs` | 硬 bug / 性能回退 |
| `research` | 要外部一手资料(后台 agent 跑) |
| `grill-with-docs` / `domain-modeling` | 有新术语/架构决策要固化(顺手写 CONTEXT.md + ADR) |
| `to-spec` / `to-tickets` | 要留痕/拆票(可选,别默认全上) |

### 路由 / 初始化

| Skill | 时机 |
|---|---|
| `setup-matt-pocock-skills` | 首次用工程技能前跑一次 |
| `ask-matt` | 不确定用哪个 skill 时 |

**大而模糊的工程**:`wayfinder` 建图(只在开大工程时用一次,平时不碰)。

## 2. 技能地图

### ① 一次性初始化
| Skill | 作用 |
|---|---|
| `setup-matt-pocock-skills` | 配置本仓库 issue tracker、triage 标签、领域文档布局。首次用工程技能前跑一次 |

### ② 路由器
| Skill | 作用 |
|---|---|
| `ask-matt` | 不确定用哪个 skill 时问它("哪种流程适合我当前情况") |

### ③ 规划 / 大工程
| Skill | 作用 |
|---|---|
| `wayfinder` | 大而模糊的 effort:建 map + 拆票 + 逐个解决到路径清晰 |
| `to-tickets` | 计划/spec/对话 → 拆成带阻塞边的票(不建 map、不进入解决流程) |
| `to-spec` | 对话 → 综合成一份 spec 发到 issue tracker(不采访,纯综合) |
| `triage` | 把 issue/PR 走状态机(categorise → verify → grill → 写 agent-ready brief) |

### ④ 设计 / 决策(HITL)
| Skill | 作用 |
|---|---|
| `grilling` / `grill-me` | 一次一问审计划/决策(默认件;grill-me 是它的用户别名) |
| `grill-with-docs` | grilling + 顺手写 ADR/词汇表(domain-modeling) |
| `batch-grill-me` | (in-progress)一轮把 frontier 问题全问出来 |
| `domain-modeling` | 定术语(ubiquitous language)+ 记 ADR |
| `codebase-design` | deep module 设计词汇(接口、seam、可测性) |
| `improve-codebase-architecture` | 扫全库找深化机会 → HTML 报告 → 挑一个再 grill |
| `prototype` | 便宜原型回答"长什么样/行为怎么定" |

### ⑤ 调研 / 诊断
| Skill | 作用 |
|---|---|
| `research` | 查一手资料落 markdown(AFK) |
| `diagnosing-bugs` | 硬 bug / 性能回退诊断循环 |

### ⑥ 实现
| Skill | 作用 |
|---|---|
| `implement` | 按 spec 或一组票去实现 |
| `tdd` | 测试先行(红-绿-重构) |

### ⑦ 交付 / git
| Skill | 作用 |
|---|---|
| `code-review` | 双轴(规范 + 需求)审改动,需 git fixed point |
| `resolving-merge-conflicts` | 解合并冲突 |
| `git-guardrails-claude-code` | (misc)装 git 危险命令拦截钩子 |
| `setup-pre-commit` | (misc)husky + lint-staged + 测试 |

### ⑧ 已废弃(被上面替代)
`design-an-interface`→codebase-design;`ubiquitous-language`→domain-modeling;`qa`→triage+diagnosing-bugs;`request-refactor-plan`→wayfinder/to-tickets

### ⑨ 未定稿(in-progress)
`batch-grill-me`、`claude-handoff`、`to-questionnaire`、`wizard`、`loop-me`、`setup-ts-deep-modules`、写作类 `writing-beats/fragments/shape`

### ⑩ 非工程(个人/效率)
`teach`(教新概念)、`handoff`(压缩会话给另一 agent)、`writing-great-skills`、`edit-article`、`obsidian-vault`、`scaffold-exercises`、`migrate-to-shoehorn`

**`handoff` 用法**(跨会话桥,`disable-model-invocation`,需主动触发):会话太满或要另开新会话时,把当前对话压缩成一份交接文档,保存到**系统临时目录**(不落工作区),含 "suggested skills" 小节建议下个 agent 调哪些技能;已在 spec/ADR/issue/commit 里的内容**按路径引用、不重复**;敏感信息脱敏。对比 `/compact`:handoff 是 fork(新会话引用该文件),compact 是 continue(同会话压缩)。用法示例:`/handoff 下一个会话要做什么`。

## 3. 推荐执行顺序

**判断第一步 = 规模 + 模糊度**:
- **大 + 模糊**(> 一个 session 装得下)→ 先 `wayfinder`
- **小 + 清楚** → 跳过地图,直达目标技能

```
① 大&模糊?
   ├─ 是 → wayfinder 建图
   │        └─ (wayfinder 内部第一步就是 grilling + domain-modeling:审出"终点"再定 scope)
   └─ 否 → 跳到 ②

② 定需求/决策  → grilling
                  └─ 有术语/架构决策要落盘 → grill-with-docs / domain-modeling

③ 设计         → codebase-design(模块接口、seam)
                  └─ "行为/长什么样没谱" → prototype

④ 需要外部资料 → research(AFK,建图阶段可并行)

⑤ 实现         → tdd(测试先行)
                  └─ 中途出 bug → diagnosing-bugs

⑥ 交付验收     → code-review(Standards + Spec 双轴)
                  └─ 合并冲突 → resolving-merge-conflicts
```

## 4. 小任务链路 / 新增功能 playbook(新会话)

```
0. 开场接上下文 + 查护栏:
   /mattpocock-skills:wayfinder .scratch/threadpool
   或 "读 CLAUDE.md、.scratch/threadpool/map.md、README.md,我要加新功能:X"
   ⚠ 先查 map 的 locked 约束和 Out of scope,别撞护栏(如 FIFO 已锁,别加优先级)

1. 定需求(有决策要审): /mattpocock-skills:grilling
   (有新术语/架构决策要固化 → 改 /grill-with-docs)

2. 落 spec(可选,留痕时): /mattpocock-skills:to-spec
   或按 issue-tracker 约定开一张票

3. 实现(测试先行): /mattpocock-skills:tdd
   验证: cmake --build build && ctest --test-dir build --output-on-failure

4. 审改动: /mattpocock-skills:code-review  (指定 fixed point,如 HEAD~1)

5. 提交 + 推送: git add -A && git commit -m "..." && git push
```

**小任务最小闭环**:`grilling → tdd → code-review`(to-spec/to-tickets/grill-with-docs 都是按需插入的可选项,别默认全上)。

**to-spec vs to-tickets 关系**:to-tickets 的输入是"计划/spec/对话"三选一,可跳过 spec 直接从对话拆;to-spec 是它的**可选前置**(需要独立 spec 文档留存时才走 `对话 → to-spec → to-tickets`)。

## 5. wayfinder 概念(本项目实践)

| 名词 | 含义 | 本项目对应 |
|---|---|---|
| Destination | 终点(先定,决定 scope) | "可运行、测试全绿的 header-only 线程池" |
| Map | 索引而非仓库,列决策摘要 | `.scratch/threadpool/map.md` |
| Ticket | 一个决策/调研问题,一次会话的量 | `issues/01-08-*.md` |
| Blocked by | 依赖声明,**写在 ticket 文件,不在 map** | 如 05 阻塞于 02、03 |
| Frontier | open + 未被阻塞 + 未被认领,编号小优先 | 依 open/claimed/resolved 状态 |
| Claim | 工作前先 `Status: claimed`,防并发抢 | 每个 ticket 先 claim |
| Fog(雾区) | 还不能精确提问的事 → map 的 Not yet specified,后续"毕业"成票 | "README 要不要" |
| Out of scope | 明确排除,永不毕业 | 网络、优先级、动态伸缩、cancellation |

**tracker 约定**(本地 markdown):见 `docs/agents/issue-tracker.md`。
- 依赖关系来自各 ticket 头部的 `Blocked by: NN,NN` 行;frontier = open + unblocked + unclaimed,编号小优先。
- 解析流程:claim → 干活 → ticket 写 `## Answer` → 置 `Status: resolved` → map 的 Decisions-so-far 追加一行(gist+链接)→ 清已毕业的雾区 → 看新 frontier。
- `code-review` 联动:它要求 tracker 已就位——若 `docs/agents/issue-tracker.md` 缺失,会提示先跑 `/setup-matt-pocock-skills`。

**纸面产物:map vs spec,以及 ADR**(同一 effort 里两类完全不同的纸面)

- **map(wayfinder) vs spec(to-spec)**:

| | map | spec |
|---|---|---|
| 出处 | wayfinder 的决策地图 | grilling 访谈后 to-spec 综合 |
| 本质 | 探索型 effort 的**活日志** | 构建型 effort 的**冻结契约** |
| 回答的问题 | 「这个雾团走到哪了、还剩什么雾」 | 「要建成什么、精确长什么样」 |
| 决策粒度 | 每条决策是独立 ticket + 依赖边,map 只是索引 | 锁定决策内联收敛成一个清单 |
| 时序 | 活的,随 ticket resolved 增长 | 时间点上的契约 |
| 关系 | 雾散后「塌缩」成 spec(to-spec) | map 的收敛产物 |

- **ADR = Architecture Decision Record(架构决策记录)**:记录一个**难反转的架构决策**(背景 → 决策 → 后果)的短文档,落在 `docs/adr/NNNN-<slug>.md`,递增编号形成决策史。用途:难反转决定留下理由与出处;翻案旧约束时留下痕迹;是未来冲突检测的地基(domain.md 约定:输出与某条 ADR 冲突要显式标注)。本仓库第一条:ADR-0001「去 Asio、换纯 std 后端」,显式翻案旧 map 锁定的 io_context 核心架构。

## 6. grilling 要点

- HITL:决策是用户的,一次一问,每个问题给推荐答案,等你反馈再问下一个。
- 事实自查,不问用户;**先把"已锁定 vs 待定"分开**,避免重复问。
- 达成共识前不落笔;产出(骨架/文档)确认后再写回 ticket。

## 7. code-review 双轴

- **Standards(规范轴)= 代码怎么写的**:仓库规范 + Fowler 坏味道基线(重复、魔法布尔、数据竞争等)。
- **Spec(需求轴)= 做的是不是对**:对照原始 spec/map/tickets,查缺失、跑偏、做错。
- 两轴**并行子代理**跑,报告**并排呈现、不合并打分**——一个改动可以"写得好但做错需求"(Standards 过 Spec 挂),反之亦然。
- 需要 git:diff = 自某个 fixed point(commit/branch/tag)起的改动;非 git 仓库先 `git init`。
- review 范围要排除 vendor / throwaway 代码(本仓库排除 `third_party/` 与 `prototype/`)。

## 8. 新会话如何快速熟悉项目

- **学习/理解代码库:不需要任何 skill。** skills 是工作流程技能,不"懂"代码;新会话里的 Claude 靠读文件懂。
- 现成学习材料:README.md(API 概览)、`include/thread_pool/thread_pool.hpp`(注释密集)、tests/ + examples/(行为即文档)、`.scratch/threadpool/map.md` + tickets(**设计理由**——最有价值)、`.scratch/threadpool-std/spec.md`(第二次换心实战的冻结契约)。
- 结构化学习可用:`/mattpocock-skills:teach`。
- **将来要开发**(新功能/重构)才需要让 skills"熟悉":补 `CLAUDE.md` 指针 + `CONTEXT.md` + `docs/adr/`(让 domain.md 约定生效、skill 自动读)。

## 9. 本仓库实战记录(ThreadPool)

> 本节是**第一次实战(Asio 版)当时的状态快照**。仓库当前状态以 §9.1 之后为准:已去 Asio、共 5 个 commit(初版 → code-review 修复 → 文档 → 换心)。

- 走法:wayfinder 建图 → 逐票解决(01 research / 02 prototype / 04 grilling / 03 grilling / 05-07 task)→ code-review 收尾。
- 7/8 ticket 已关闭;08(回收分配器跨平台验证)由用户明确跳过,保持 open。
- **环境坑**:
  - MinGW 运行时 PATH 遮蔽(旧 Git 自带 MinGW 在工具链之前)→ 运行 0xC0000139;测试/示例目标加 `-static` 规避。
  - asio 1.38.2 recycling allocator 在 MinGW 跨线程崩溃 → `ASIO_DISABLE_SMALL_BLOCK_RECYCLING`。
- 仓库现在是 git 仓库,main 分支在 GitHub(Df-coders/ThreadPool),已推 2 个 commit(初版 + code-review 修复)。

### 9.1 第二次实战:thread_pool 后端换心(去 Asio,2026-08)

- **走法**:`ask-matt` 路由 → `grilling` 访谈锁决策(换心不换壳 / 纯 std 队列 / 清扫式取消)→ to-spec + to-tickets 落纸面 → 直接实现(现有 tests 当红绿驱动,未走 `tdd` 技能)→ `code-review` 双轴收尾。
- **关键决策**(访谈产出):mutex+condvar+deque 队列、`unique_ptr` 类型擦除保留 move-only、单队列 + `cancellable` 标志、`stop()` 锁内清扫 pending submit(→ `broken_promise`)而 post 排空、幂等关闭。
- **决策纸面**:`.scratch/threadpool-std/`(spec + 01 实现核心 / 02 清理文档)+ `docs/adr/0001-pure-std-threadpool-backend.md`(显式翻案旧 map 已锁定的 io_context 核心架构约束)。
- **技能执行注意**(重要,已记入全局记忆 `follow-real-skill-templates`):
  - `to-spec` / `to-tickets` / `grill-with-docs` / `implement` **在插件磁盘存在,但本会话不在 Skill 可调用列表**(`disable-model-invocation: true`)。对策:**读插件磁盘上的真实 `SKILL.md`,按其模板忠实执行**,勿凭仓库约定即兴发挥。
  - `to-spec` 真实模板:Problem Statement / Solution / **User Stories(长列表)** / Implementation Decisions(**禁写文件路径**)/ Testing Decisions / Out of Scope / Further Notes;step 2 先与用户确认测试 seam。
  - `to-tickets` 真实模板:tracer-bullet **垂直切片** + 阻塞边;每票"What to build / Blocked by / Status: ready-for-agent / 验收 checkbox";发布前先向用户确认 granularity 与阻塞边。
- **C++ 实现坑**(换心踩到,一次性记下):
  - 带虚函数的基类**不是 aggregate**,`{bool}` 列表初始化失败 → 需显式构造函数。
  - `std::remove_if` 需 `#include <algorithm>`。
  - 成员函数 `error_handler()` 在类作用域**遮蔽**类型别名 `error_handler` → 命名访问器时避开类型名。
- **环境坑**:git 全局代理端口 7897 → 7892(代理工具换端口,git `http.proxy`/`https.proxy` 需同步)。
