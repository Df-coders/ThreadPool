# mattpocock-skills 使用指南

> 本文基于在 ThreadPool 项目中实际使用 mattpocock-skills(插件 `mattpocock-skills` v1.2.0)的经验整理,是工作流速查手册。仓库约定见 `docs/agents/issue-tracker.md` 与 `docs/agents/domain.md`。

## 0. 这套技能是什么

- 一套插件式**工程工作流**技能,以斜杠命令调用(`/mattpocock-skills:<name>`)。
- 它**不"懂"代码库**,而是**读仓库文档落地约定**并编排工程活动(问决策、拆票、测、审)。
- 核心哲学:
  - **HITL(人在环)vs AFK(自主)**:HITL ticket 必须真人对谈,agent 绝不替人拍板;AFK 由 agent 独立驱动。
  - **一次会话解决一个 ticket**(research 除外;用户显式授权可连续做)。
  - **大而模糊才建图**(wayfinder);小而清楚走小任务链路。

## 1. 技能地图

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

## 2. 推荐执行顺序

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

## 3. 小任务链路 / 新增功能 playbook(新会话)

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

## 4. wayfinder 概念(本项目实践)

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

## 5. grilling 要点

- HITL:决策是用户的,一次一问,每个问题给推荐答案,等你反馈再问下一个。
- 事实自查,不问用户;**先把"已锁定 vs 待定"分开**,避免重复问。
- 达成共识前不落笔;产出(骨架/文档)确认后再写回 ticket。

## 6. code-review 双轴

- **Standards(规范轴)= 代码怎么写的**:仓库规范 + Fowler 坏味道基线(重复、魔法布尔、数据竞争等)。
- **Spec(需求轴)= 做的是不是对**:对照原始 spec/map/tickets,查缺失、跑偏、做错。
- 两轴**并行子代理**跑,报告**并排呈现、不合并打分**——一个改动可以"写得好但做错需求"(Standards 过 Spec 挂),反之亦然。
- 需要 git:diff = 自某个 fixed point(commit/branch/tag)起的改动;非 git 仓库先 `git init`。
- review 范围要排除 vendor / throwaway 代码(本仓库排除 `third_party/` 与 `prototype/`)。

## 7. 新会话如何快速熟悉项目

- **学习/理解代码库:不需要任何 skill。** skills 是工作流程技能,不"懂"代码;新会话里的 Claude 靠读文件懂。
- 现成学习材料:README.md(API 概览)、`include/thread_pool/thread_pool.hpp`(注释密集)、tests/ + examples/(行为即文档)、`.scratch/threadpool/map.md` + tickets(**设计理由**——最有价值)。
- 结构化学习可用:`/mattpocock-skills:teach`。
- **将来要开发**(新功能/重构)才需要让 skills"熟悉":补 `CLAUDE.md` 指针 + `CONTEXT.md` + `docs/adr/`(让 domain.md 约定生效、skill 自动读)。

## 8. 本仓库实战记录(ThreadPool)

- 走法:wayfinder 建图 → 逐票解决(01 research / 02 prototype / 04 grilling / 03 grilling / 05-07 task)→ code-review 收尾。
- 7/8 ticket 已关闭;08(回收分配器跨平台验证)由用户明确跳过,保持 open。
- **环境坑**:
  - MinGW 运行时 PATH 遮蔽(旧 Git 自带 MinGW 在工具链之前)→ 运行 0xC0000139;测试/示例目标加 `-static` 规避。
  - asio 1.38.2 recycling allocator 在 MinGW 跨线程崩溃 → `ASIO_DISABLE_SMALL_BLOCK_RECYCLING`。
- 仓库现在是 git 仓库,main 分支在 GitHub(Df-coders/ThreadPool),已推 2 个 commit(初版 + code-review 修复)。
