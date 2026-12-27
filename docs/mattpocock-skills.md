# mattpocock-skills 使用指南

> 本文基于在 ThreadPool 项目中实际使用 mattpocock-skills 的经验整理,是工作流速查手册。**内容已对照本机安装的插件 `mattpocock-skills` v1.3.1 校对(插件 2026-12-01 更新,本文 2026-12-27 校对)**;上一版写于 v1.2.0,过期点与变更见 §2 末尾「版本变更要点」。仓库约定见 `docs/agents/issue-tracker.md` 与 `docs/agents/domain.md`(后者仍用旧文件名,见下)。

## 0. 这套技能是什么

- 一套插件式**工程工作流**技能,在 Claude Code 里以斜杠命令调用(`/mattpocock-skills:<name>`)。技能分两类:
  - **用户触发**(user-invoked,`disable-model-invocation: true`):只能由你敲斜杠命令发起,负责**编排**;可以调用模型可触发技能,但**绝不调用另一个用户触发技能**。
  - **模型可自动触发**(model-invoked):承载可复用的纪律(如 `tdd`、`code-review`、`grilling`、`domain-modeling`),由模型在流程里按需带出;当然你也能手动敲。
- 它**不"懂"代码库**,而是**读仓库文档落地约定**并编排工程活动(问决策、拆票、测、审)。
- 核心哲学:
  - **HITL(人在环)vs AFK(自主)**:HITL 票必须真人对谈,agent 绝不替人拍板;AFK 由 agent 独立驱动(wayfinder 的 research 票就是 AFK 的,建图时可并行烧)。
  - **一次会话解决一个 ticket**(research 除外;用户显式授权可连续做)。
  - **大而模糊才建图**(wayfinder);小而清楚走小任务链路。
  - **技能与仓库文档的分工:一读一写,`CLAUDE.md` 指路。** 这套技能不"懂"代码,靠读仓库文档落地约定 —— 读什么、写在哪,由两份 `docs/agents/` 契约规定:
    - **`docs/agents/domain.md` —— 管读**(技能探索代码库前的输入约定):先读根目录 `GLOSSARY.md`(词汇表,**v1.3.0 前的旧名 `CONTEXT.md`**)与 `docs/adr/`(决策史);输出命名用词汇表术语,与既有 ADR 冲突要**显式标注**而非静默推翻;缺这些文件时**静默跳过**,不主动建议创建(留给 `/domain-modeling`、`/grill-with-docs` 惰性补)。本仓库是单上下文布局:根目录一个 `GLOSSARY.md` + `docs/adr/`(**`GLOSSARY.md` 目前尚不存在**,按约定缺则静默、留给 `/domain-modeling` 惰性建;`docs/adr/` 已有 ADR-0001)。本仓库 `docs/agents/domain.md` 与 `CLAUDE.md` 的指针已同步为插件 1.3.1 的新名 `GLOSSARY.md` / `GLOSSARY-MAP.md`(2026-12-27)。
    - **`docs/agents/issue-tracker.md` —— 管写**(issue/spec 落盘约定):一功能一目录 `.scratch/<feature-slug>/`,spec 为 `spec.md`,票为 `issues/NN-<slug>.md` **一票一文件**,`Status:` 记状态机,`Blocked by:` 记依赖边,frontier/claim/resolve 操作见 wayfinder。wayfinder 的 map + 子票同走这份约定。v1.3.1 的本地 markdown 模板仍是这一套。
    - **`CLAUDE.md`** —— 入口指针:把这两份契约指给 agent(本仓库 CLAUDE.md 的工作区版本已重新加入该指针;§8 的"让技能熟悉仓库"即补 `GLOSSARY.md` + `docs/adr/` + 指针)。
    - **机制**:技能是**指令模板**、不是"读者"——被调用时把对应 `SKILL.md` 的指令加载进 agent 上下文,再由 agent 去读指令点名的文件。**大多数技能不直接读** `docs/agents/*.md`,而是直接读其约定产物(`GLOSSARY.md` / `docs/adr/` / `.scratch/` 下的 map/spec/issues);真正**每会话必读**的只有 `CLAUDE.md`(作为项目指令自动注入上下文)。

## 1. 高频技能清单(日常就这几把)

> **一句话**:日常高频就三个环节 —— 定需求(`grill-with-docs` 仓库内 / `grill-me` 仓库外,背后是模型自动调的 `grilling`)→ 实现(`implement` 驱动 `tdd`)→ 验收(`code-review`,要 PR 加 `pr`,收尾复盘 `retro`)。不知道用哪个时问 `ask-matt`,其余全部按需触发。

### 核心三件套(每次改动都用 = 最小闭环)

| Skill | 时机 | 干什么 |
|---|---|---|
| `grill-with-docs` / `grill-me`(底层 `grilling`) | **每次改动前** | 按轮提问审计划/决策,对齐需求(README:Use them _every_ time you want to make a change)。仓库内有工作目录用 `grill-with-docs`(顺手更新 GLOSSARY.md/ADR);只是聊、不想落盘或在仓库外,用无状态的 `grill-me` |
| `tdd` | 实现时 | 红-绿-重构,测试先行(模型自动调用;`implement` / `implement-spec` 在约定 seam 驱动) |
| `code-review` | 交付前 | 双轴(规范 + 需求)审改动,需 git fixed point(`implement` / `implement-spec` 完成时自动带出) |

### 按需高频

| Skill | 时机 |
|---|---|
| `diagnosing-bugs` | 硬 bug / 性能回退 |
| `research` | 要外部一手资料(后台 agent 跑) |
| `implement-spec` | 已写好 spec、想整份并行实现(按任务图派 subagent) |
| `retro` | code-review 之后 / 想复盘:把会话里的摩擦沉淀成环境改进 |
| `domain-modeling` | 有新术语/架构决策要固化(写 GLOSSARY.md + ADR;`grill-with-docs` 已内含) |
| `to-spec` / `to-tickets` | 要留痕/拆票(可选,别默认全上;wayfinder 清图后由 `to-spec` 交棒) |
| `pr` | 要开 PR(模型自动调,按 Summary / Evidence / Merge Danger 模板写正文) |
| `writing-for-agents` | 写/改 skill、CLAUDE.md/AGENTS.md 等 agent 消费的文档时(模型自动调用;v1.3.x 改名自 `writing-great-skills`) |

### 路由 / 初始化

| Skill | 时机 |
|---|---|
| `setup-matt-pocock-skills` | 首次用工程技能前跑一次 |
| `ask-matt` | 不确定用哪个 skill 时 |

**大而模糊的工程**:`wayfinder` 建图(只在开大工程时用一次,平时不碰)。它产出的是**决策地图而非交付物**;清图后交 `/to-spec` → `/to-tickets` → `/implement`(详见 §5)。

## 2. 技能地图(按已安装插件 v1.3.1 校对)

> 图例:🔒 = **用户触发**(`disable-model-invocation: true`),只能由你敲斜杠命令发起、负责编排,可调用模型可触发技能,但不会调用另一个用户触发技能;其余 = **模型可自动触发**,承载可复用的纪律,也会在流程中被 agent 自动带出(你也能手动敲)。标注 `(in-progress)` / `(misc)` 的只在插件仓库磁盘上,**不在已安装插件的技能清单里**,要逐个用需另装;misc 已冻结不维护。

### ① 一次性初始化
| Skill | 作用 |
|---|---|
| `setup-matt-pocock-skills` 🔒 | 配置本仓库 issue tracker、triage 标签、领域文档布局(GLOSSARY.md / ADR 的约定)。首次用工程技能前跑一次 |

### ② 路由器
| Skill | 作用 |
|---|---|
| `ask-matt` 🔒 | 不确定用哪个 skill 时问它("哪种流程适合我当前情况") |

### ③ 规划 / 大工程
| Skill | 作用 |
|---|---|
| `wayfinder` 🔒 | 大而模糊的 effort:建 map + 拆决策票 + 逐个解决到路径清晰。**产出决策、不产出交付物**;清图后交棒 `/to-spec` |
| `to-tickets` 🔒 | 计划/spec/对话 → 拆成带阻塞边的票(不建 map、不进入解决流程);宽重构用 expand–contract 分阶段 |
| `to-spec` 🔒 | 对话 → 综合成一份 spec 发到 issue tracker(不采访,纯综合;先与你确认测试 seam) |
| `triage` 🔒 | 把别人提的 issue/PR 走状态机(categorise → verify → grill → 写 agent-ready brief);不 triage 自己用 to-tickets 拆出的票 |

### ④ 设计 / 决策(HITL)
| Skill | 作用 |
|---|---|
| `grill-with-docs` 🔒 | **仓库内首选入口**:grilling + 把结论写进 GLOSSARY.md / ADR(调 domain-modeling) |
| `grill-me` 🔒 | 无状态入口:grilling 聊完就散,不落盘;仓库外只适用它 |
| `grilling` | 背后的提问原语(模型自动调用;按轮问 frontier,详见 §6) |
| `domain-modeling` | 定术语 + 记 ADR:维护 GLOSSARY.md;ADR 只在"难反转 + 缺上下文会困惑 + 真实权衡"时提 |
| `codebase-design` | deep module 设计词汇(接口、seam、可测性) |
| `improve-codebase-architecture` 🔒 | 扫全库找深化机会 → HTML 报告 → 挑一个再 grill |
| `prototype` | 便宜原型回答"长什么样/行为怎么定":产出单个自包含 HTML 文件,答案留在 `prototype/<name>` 一次性分支作 primary source(经 `/handoff` 带进带出真实代码) |

> 旧版 `batch-grill-me` 已撤销——"一轮把 frontier 问出来"如今就是 `grilling` 的默认行为。

### ⑤ 调研 / 诊断
| Skill | 作用 |
|---|---|
| `research` | 查一手资料,落一份带引用的 markdown(AFK,后台 agent) |
| `diagnosing-bugs` | 硬 bug / 性能回退诊断循环;修完 ask-matt 建议 `/retro`(缺 seam 时考虑 `/improve-codebase-architecture`) |

### ⑥ 实现
| Skill | 作用 |
|---|---|
| `implement` 🔒 | 按 spec 或票实现:带票号则先取票报标题 → 在约定 seam 调 tdd → 类型检查/测试 → 调 code-review → 提交到当前分支 |
| `implement-spec` 🔒 | 整份 spec 一次实现:读票为任务图 → 后台 implementer 子代理各在独立 worktree 并行做 → merger 汇入一条 integration branch → 全部完成后在集成分支统一 code-review;PR 只在 tracker 以 PR 关单或你要求时才开,不默认开 |
| `tdd` | 测试先行(红-绿-重构);模型自动调用,由 implement / implement-spec 在约定 seam 驱动 |
| `wizard` | 模型自动生成交互式 bash 向导,带你走必须人工点的步骤(第三方配置、凭据/CI secrets、一次性迁移);能由 agent 做的不会派给向导 |

### ⑦ 交付 / git
| Skill | 作用 |
|---|---|
| `code-review` | 双轴(规范 + 需求)审改动,需 git fixed point;`implement` / `implement-spec` 完成时会自动调 |
| `pr` | 写 PR 正文(模型自动触发):`## Summary`(最小可视化:pseudocode / 调用树 / 组件树 / 文件树 / mermaid / diff)、`## Evidence`(Before/After)、`## Merge Danger`(Door: one-way/two-way + Blast Radius 一词) |
| `retro` 🔒 | 复盘(在出问题的会话里跑):回头看会话,建议改 agent 的环境而不是代码——导航指针、自动检查、编码规范、工具经济、信息获取;机械性违规优先做确定性检查(linter/钩子/CI),CODING_STANDARDS.md 只留判断题 |
| `git-guardrails-claude-code` | (misc,已冻结)装 git 危险命令拦截钩子 |
| `setup-pre-commit` | (misc,已冻结)husky + lint-staged + 测试 |

### ⑧ 已移除 / 改名(旧名 → 现状)
- v1.1.x → v1.2.0 移除:`design-an-interface`→codebase-design;`ubiquitous-language`→domain-modeling;`qa`、`request-refactor-plan`、`edit-article`、`obsidian-vault` 删除(无同名替代);`writing-great-skills`→改名 `writing-for-agents`(自 v1.2.2 起为模型自动调用);`batch-grill-me` 撤销,按轮提问并入 `grilling` 默认。
- v1.3.0 移除:`resolving-merge-conflicts`(无替代,合并冲突直接让 agent 处理)。
- v1.3.0 改名:`CONTEXT.md` / `CONTEXT-MAP.md` → `GLOSSARY.md` / `GLOSSARY-MAP.md`;**技能只认新名**。已有的旧文件应 `git mv` 过去。

### ⑨ 未定稿(in-progress,仅磁盘)
`chief-of-staff`、`claude-handoff`、`loop-me`、`setup-ts-deep-modules`、写作类 `writing-beats` / `writing-fragments` / `writing-shape`。全部标了 `disable-model-invocation`,即用户触发;不在已安装插件清单里。已毕业移出:`to-questionnaire`、`wizard`(v1.2.0);`batch-grill-me` 则已撤销。

### ⑩ 非工程(个人/效率)

- **随插件发布(productivity)**:`teach` 🔒(教新概念)、`handoff` 🔒(压缩会话给另一 agent)、`wait-what` 🔒(消息没听懂时敲它,让 agent 用一点上下文 + 简化英语 + 仓库词汇表重讲)、`to-questionnaire` 🔒(把你一个人答不了的决策,转成给那位能答的人填的问卷)、`writing-for-agents`(模型自动调用;写/改 agent 消费的文档:skill / CLAUDE.md / AGENTS.md;审触发词、no-op、完成标准;v1.3.x 改名前叫 `writing-great-skills`)。
- **misc(仅磁盘,已冻结)**:`scaffold-exercises`、`migrate-to-shoehorn`、`git-guardrails-claude-code`、`setup-pre-commit`。
- **已删除**:`edit-article`、`obsidian-vault`。

**`handoff` 用法**(跨会话桥,`disable-model-invocation`,需主动触发):会话太满或要另开新会话时,把当前对话压缩成一份交接文档,保存到**系统临时目录**(不落工作区),含 "suggested skills" 小节建议下个 agent 调哪些技能;已在 spec/ADR/issue/commit 里的内容**按路径引用、不重复**;敏感信息脱敏。对比 `/compact`:handoff 是 fork(新会话引用该文件),compact 是 continue(同会话压缩)。ask-matt v1.3.1 的定位:handoff **只窄用**——换 harness、换目录、交给同事、阶段中 fork 旁支;同一阶段收尾的默认是 `/compact`。用法示例:`/handoff 下一个会话要做什么`。

### 版本变更要点(v1.2.0 → v1.3.1,2026-12-27 校对)

- **v1.3.0**:`implement-spec`、`pr`、`retro` 毕业进插件;移除 `resolving-merge-conflicts`(无替代);领域文档全量改名 `CONTEXT.md`→`GLOSSARY.md`。跨技能调用统一改成显式的 "Call the Skill tool with ...",不再写裸 `/skill` 名。
- **v1.3.1**:修文档交接——`diagnosing-bugs` 修完后由 ask-matt 指向 `/retro`(缺 seam 时才是 `/improve-codebase-architecture`)。
- **v1.2.0**:`grilling` / `grill-me` / `grill-with-docs` / `triage` 改为按轮问 frontier;`writing-for-agents` 改名并在 v1.2.2 起为模型自动调用;`wait-what`、`to-questionnaire`、`wizard` 加入并毕业;`prototype` 改为自包含 HTML 并作为 primary source 留在 `prototype/<name>` 分支;`wayfinder` 的票改称 decision ticket、建图时并行起 research 子代理;移除六个旧技能(见 §2 ⑧)。
- 更早进入插件(v1.2.0 起以原生 Claude Code 插件发布):插件清单只收 engineering + productivity;in-progress 与 misc 不在清单内。

## 3. 推荐执行顺序

**判断第一步 = 规模 + 模糊度**:
- **大 + 模糊**(> 一个 session 装得下)→ 先 `wayfinder`
- **小 + 清楚** → 跳过地图,直达目标技能

```
① 大&模糊?
   ├─ 是 → wayfinder 建图
   │        ├─ 内部先 grilling + domain-modeling:审出"终点"再定 scope
   │        ├─ research 票在建图时并行烧掉(AFK,后台 research 子代理)
   │        └─ 清图后交棒:/to-spec → /to-tickets → /implement(不直接从 map 去实现,
   │           除非 effort 很小或 map 显式声明携带实现)
   └─ 否 → 跳到 ②

② 定需求/决策  → /grill-with-docs(仓库内首选:按轮问 frontier,顺带把术语/架构决策
                  │                 写进 GLOSSARY.md / ADR)
                  └─ 只是聊、不想落盘或在仓库外 → /grill-me(无状态)
                     (两者与 implement-spec / wayfinder 内部共用 grilling 原语)

③ 设计         → codebase-design(模块接口、seam)
                  └─ "行为/长什么样没谱" → prototype(单文件 HTML,原型留在 prototype/<name>
                     分支作 primary source;经 /handoff 带进带出)

④ 需要外部资料 → research(AFK,建图阶段可并行)

⑤ 实现         → /implement 逐票(票间 /clear)或 /implement-spec 整份并行
                  ├─ 内部驱动 tdd(测试先行)
                  └─ 中途出硬 bug → diagnosing-bugs

⑥ 交付验收     → code-review(Standards + Spec 双轴)
                  ├─ 开 PR → /pr(Summary / Evidence / Merge Danger)
                  └─ 收尾复盘 → /retro

合并冲突:不再有专用技能(v1.3.0 已移除 resolving-merge-conflicts),直接让 agent 处理。
```

## 4. 小任务链路 / 新增功能 playbook(新会话)

```
0. 开场接上下文 + 查护栏:
   读 CLAUDE.md、.scratch/threadpool/map.md、README.md,说清"我要加新功能:X"
   (wayfinder 只在"大而模糊"时重新建图/续图;小任务别为此建图,读 map 约束即可)
   ⚠ 先查 map 的 locked 约束和 Out of scope,别撞护栏(如 FIFO 已锁,别加优先级)

1. 定需求(有决策要审): /mattpocock-skills:grill-with-docs
   (仓库内首选:grilling 按轮问 + 顺手更新 GLOSSARY.md / ADR;
    只是聊、不想落盘 → /mattpocock-skills:grill-me)

2. 落 spec / 拆票(可选,留痕或跨会话时):
   /mattpocock-skills:to-spec → /mattpocock-skills:to-tickets
   或按 issue-tracker 约定开一张票

3. 实现(测试先行):
   /mattpocock-skills:implement(说明票号或"按 spec 实现";内部在约定 seam 调 tdd,
   完成后自动调 code-review)
   或直接 /mattpocock-skills:tdd 小步红绿;整份 spec 并行 → /mattpocock-skills:implement-spec
   验证: cmake --build build && ctest --test-dir build --output-on-failure

4. 审改动: /mattpocock-skills:code-review  (指定 fixed point,如 HEAD~1;未给会追问)
   注:implement / implement-spec 完成时会自动带一次;单独手动审时再指定 fixed point

5. 提交 + 推送: git add -A && git commit -m "..." && git push
   要开 PR → /mattpocock-skills:pr;复盘 → /mattpocock-skills:retro
```

**小任务最小闭环**:`grill-with-docs`(或 `grill-me`)→ `implement` / `tdd` → `code-review`(要沉淀再加 `retro`;to-spec / to-tickets / implement-spec / pr 按需插入,别默认全上)。

**to-spec vs to-tickets 关系**:to-tickets 的输入是"计划/spec/对话"三选一,可跳过 spec 直接从对话拆;to-spec 是它的**可选前置**(需要独立 spec 文档留存时才走 `对话 → to-spec → to-tickets`)。

**to-tickets 的 v1.3.1 例外**:宽重构(wide refactor)不硬切垂直切片,改用 expand–contract 分阶段拆票。

## 5. wayfinder 概念(本项目实践)

| 名词 | 含义 | 本项目对应 |
|---|---|---|
| Destination | 终点(先定,决定 scope)。wayfinder 先调 `grilling` + `domain-modeling` 把终点问出来 | "可运行、测试全绿的 header-only 线程池" |
| Plan, don't do | wayfinder 默认**只产出决策、不产出交付物**;effort 可在 map 的 Notes 显式覆盖 | `.scratch/threadpool/map.md` 的 Notes 写明"本 effort 携带实现"——那次实践对默认的覆盖 |
| Map | 索引而非仓库:正文有 Destination / Notes / Decisions so far / Not yet specified / Out of scope;只做索引,内容在各 ticket | `.scratch/threadpool/map.md` |
| Ticket(decision ticket) | 一个还需要做的决策或调研问题,一次会话的量;类型 `research`(AFK)/ `prototype`(HITL)/ `grilling`(HITL)/ `task`(HITL 或 AFK) | `issues/01-08-*.md` |
| Blocked by | 依赖声明。真实 tracker 优先用原生阻塞关系;本地 markdown 没有原生依赖,所以**写在 ticket 文件头部、不在 map** | 如 05 阻塞于 02、03 |
| Frontier | open + 未被阻塞 + 未被认领的票;本项目按编号小优先 | 依 open/claimed/resolved 状态 |
| Claim(认领) | 工作前先认领:真实 tracker 设 assignee;本地 markdown 用 `Status: claimed`,防并发抢 | 每个 ticket 先 claim |
| Fog(雾区) | 还不能精确提问的事 → map 的 Not yet specified,后续"毕业"成票(判定标准:现在能不能精确表述这个问题,能就建票,哪怕它还被阻塞) | "README 要不要" |
| Out of scope | 明确排除,永不毕业(只有重画 Destination 才可能回来) | 网络、优先级、动态伸缩、cancellation |

**1.3.x 规格的要点**:
- **按类型解票**:看 `wayfinder:<type>` 标签(本地 markdown 看文件头 `Type:` 行),别凭正文猜。`research` → `research` 子代理;`prototype` → `prototype`;`grilling` → `grilling` + `domain-modeling`;`task` → 直接实现,可以 HITL 也可以 AFK。
- **research 票在建图时就并行烧掉**:建图时对每个 research 票起后台 `research` 子代理,发现写进一次性分支 `research/<name>` 并 push、不开 PR、**永不合并**,只在对应票上留指针。
- **清图后不直接实现**:wayfinder 产出决策地图,清图后交棒 `/to-spec`(把已链接的决策收敛成可建计划)→ `/to-tickets` → `/implement`。只有当 effort 其实很小、或 map 显式声明(如本项目的 Notes 覆盖)时,才直接从 map 走实现。
- **节奏**:载入 map(先看摘要)→ 挑 frontier 票并 claim → 按类型解 → 写答案/关票 → 在 map 的 Decisions so far 追加一行指针 → 把新毕业的雾区建票、把已过期的移出/划出 scope → 看新 frontier。一次会话最多解一票(research 除外)。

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

- **ADR = Architecture Decision Record(架构决策记录)**:记录一个**难反转的架构决策**(背景 → 决策 → 后果)的短文档,落在 `docs/adr/NNNN-<slug>.md`,递增编号形成决策史。v1.3.1 的 `domain-modeling` 收紧了口径:只有同时满足 **难反转 + 缺上下文会让人困惑 + 是真实权衡的结果** 才提 ADR。用途:难反转决定留下理由与出处;翻案旧约束时留下痕迹;是未来冲突检测的地基(domain.md 约定:输出与某条 ADR 冲突要显式标注)。本仓库第一条:ADR-0001「去 Asio、换纯 std 后端」,显式翻案旧 map 锁定的 io_context 核心架构。

## 6. grilling 要点(1.3.x:按轮问 frontier)

- **HITL:决策是用户的**。**按轮提问当前 frontier**:一轮把当前所有"前提已定、现在就能精确问"的问题编号列出(每题给推荐答案、题间用分隔线),等你答完这一轮,再重新计算下一轮 frontier;依赖未定答案的问题留到后面的轮次。
- **事实是 agent 的活,不是用户的**:事实自己查(可派后台 subagent),而且不等它——同一轮里其余不依赖该事实的问题照问,依赖它的下游问题等结果出来再问。
- 先把"已锁定 vs 待定"分开,避免重复问;**frontier 空 = 访谈完成**。未获你确认"共识"前不行动(骨架/文档/票要你确认后再写回)。
- `grill-me`(无状态)、`grill-with-docs`(仓库内,顺带落 GLOSSARY.md / ADR)都只是 `grilling` 的入口;旧版"一次一问"的流程已经过时。

## 7. code-review 双轴(1.3.1)

- **Standards(规范轴)= 代码怎么写的**:仓库规范(CLAUDE.md、CODING_STANDARDS.md、CONTRIBUTING.md 必查)+ Fowler 坏味道基线(重复、魔法布尔、数据竞争等)。坏味道永远是判断题:仓库规范优先于基线,工具已强制执行的跳过。
- **Spec(需求轴)= 做的是不是对**:对照原始 spec/map/tickets,查缺失、跑偏、做错。spec 来源按顺序:提交里的 issue 引用(按 tracker 取)→ 用户给的路径 → `docs/`、`specs/`、`.scratch/` 下与当前分支/特性匹配的 spec → 都没有就问;你答"确实没有"时 Spec 轴跳过并注明。
- 两轴**并行子代理**跑,报告各自放在 `## Standards` 与 `## Spec` 下,**不合并、不重排**——一个改动可以"写得好但做错需求"(Standards 过 Spec 挂),反之亦然。结尾**每轴一行小结**(该轴问题总数 + 最严重项),不选跨轴总冠军。
- 需要 git:diff = 自某个 fixed point 起的改动,具体是 `git diff <fixed-point>...HEAD`(三点,对 merge-base)+ `git log <fixed-point>..HEAD --oneline`。fixed point 可以是 commit/branch/tag(如 `HEAD~1`、`main`);没给会问你;ref 无效或 diff 为空立即报错。
- **本仓库实践**(非技能自带):review 范围排除 vendor / throwaway 代码——`third_party/`(doctest)与 `prototype/`;插件 1.3.1 的 SKILL.md 本身没写排除规则,这是我们沿用下来的使用约定。

## 8. 新会话如何快速熟悉项目

- **学习/理解代码库:不需要任何 skill。** skills 是工作流程技能,不"懂"代码;新会话里的 Claude 靠读文件懂。
- 现成学习材料:README.md(API 概览)、`include/thread_pool/thread_pool.hpp`(注释密集)、tests/ + examples/(行为即文档)、`.scratch/threadpool/map.md` + tickets(**设计理由**——最有价值)、`.scratch/threadpool-std/spec.md`(第二次换心实战的冻结契约)。
- 结构化学习可用:`/mattpocock-skills:teach`。
- **将来要开发**(新功能/重构)才需要让 skills"熟悉":确保 `CLAUDE.md` 指针在(本仓库工作区版本已有)+ 根目录 `GLOSSARY.md`(插件 1.3.x 的词汇表;旧名 `CONTEXT.md`)+ `docs/adr/`。词汇表不必提前造文件:domain.md 约定缺则静默跳过,由 `/domain-modeling` 或 `/grill-with-docs` 在真有术语时惰性创建。本仓库 `docs/agents/domain.md` 与 `CLAUDE.md` 的指针已同步为新名 `GLOSSARY.md` / `GLOSSARY-MAP.md`。

## 9. 本仓库实战记录(ThreadPool)

> 本节是**第一次实战(Asio 版)当时的状态快照**。仓库当前状态(截至 2026-12-27):已去 Asio(`.scratch/threadpool-std/`),main 共 7 个 commit(初版 → code-review 修复 → 新增指南 → 撤销 CLAUDE.md 指针 → 换纯 std 后端 → 指南补充 → prototype 结论);origin/main 在 `3a19703`,本地 `f2d6665` 未推送;工作区另有未提交改动(`.gitignore`、`CLAUDE.md`、`docs/agents/domain.md`、本指南)。

- 走法:wayfinder 建图 → 逐票解决(01 research / 02 prototype / 04 grilling / 03 grilling / 05-07 task)→ code-review 收尾。
- 7/8 ticket 已关闭;08(回收分配器跨平台验证)由用户明确跳过,保持 open。
- **环境坑**:
  - MinGW 运行时 PATH 遮蔽(旧 Git 自带 MinGW 在工具链之前)→ 运行 0xC0000139;测试/示例目标加 `-static` 规避。
  - asio 1.38.2 recycling allocator 在 MinGW 跨线程崩溃 → `ASIO_DISABLE_SMALL_BLOCK_RECYCLING`。
- 仓库现在是 git 仓库,main 分支在 GitHub(Df-coders/ThreadPool),已推 2 个 commit(初版 + code-review 修复)。

### 9.1 第二次实战:thread_pool 后端换心(去 Asio,2026-08)

- **走法**:`ask-matt` 路由 → `grilling` 访谈锁决策(换心不换壳 / 纯 std 队列 / 清扫式取消;当时还是"一次一问"的旧版 grilling,1.2.0 起已改为按轮问 frontier,见 §6)→ to-spec + to-tickets 落纸面 → 直接实现(现有 tests 当红绿驱动,未走 `tdd` 技能)→ `code-review` 双轴收尾。
- **关键决策**(访谈产出):mutex+condvar+deque 队列、`unique_ptr` 类型擦除保留 move-only、单队列 + `cancellable` 标志、`stop()` 锁内清扫 pending submit(→ `broken_promise`)而 post 排空、幂等关闭。
- **决策纸面**:`.scratch/threadpool-std/`(spec + 01 实现核心 / 02 清理文档)+ `docs/adr/0001-pure-std-threadpool-backend.md`(显式翻案旧 map 已锁定的 io_context 核心架构约束)。
- **技能执行注意**(重要,已记入全局记忆 `follow-real-skill-templates`):
  - `to-spec` / `to-tickets` / `grill-with-docs` / `implement` / `implement-spec` / `wayfinder` / `retro` 等**用户触发**技能(`disable-model-invocation: true`)在插件磁盘存在,但**不会出现在模型的 Skill 可调用列表**——只能由用户敲斜杠命令发起。对策:**读插件磁盘上的真实 `SKILL.md`,按其模板忠实执行**,勿凭仓库约定即兴发挥;或者请用户直接敲对应斜杠命令(模型自动触发的 `tdd` / `domain-modeling` 等仍会被自动带出)。
  - `to-spec` 真实模板:Problem Statement / Solution / **User Stories(长列表)** / Implementation Decisions(**禁写文件路径与代码片段**;prototype 产出的决策密集片段例外)/ Testing Decisions / Out of Scope / Further Notes;step 2 先与用户确认测试 seam;发布时打 `ready-for-agent` 标签。
  - `to-tickets` 真实模板:tracer-bullet **垂直切片** + 阻塞边;每票"What to build / Blocked by / Status: ready-for-agent / 验收 checkbox";发布前先向用户确认 granularity 与阻塞边。v1.3.1 新增强制例外:**宽重构**(wide refactor)不硬切垂直切片,改用 expand–contract 分阶段拆票。
- **C++ 实现坑**(换心踩到,一次性记下):
  - 带虚函数的基类**不是 aggregate**,`{bool}` 列表初始化失败 → 需显式构造函数。
  - `std::remove_if` 需 `#include <algorithm>`。
  - 成员函数 `error_handler()` 在类作用域**遮蔽**类型别名 `error_handler` → 命名访问器时避开类型名。
- **环境坑**:git 全局代理端口 7897 → 7892(代理工具换端口,git `http.proxy`/`https.proxy` 需同步)。
