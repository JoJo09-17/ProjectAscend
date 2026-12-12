# Codex 工作区导入

本目录是从用户原有 Codex 工作区（`C:\Users\asus\.codex`）导入 ProjectAscend 项目历史与配置的归档。导入完成于 2026-11-16，由 DeepSeek Harness 执行。

## 为什么有这份归档

本项目 2026-09 至 2026-11 的开发由 Codex 完成，共 245 个会话记录。这些会话里有大量「为什么这么定」「哪一步还没做完」的上下文，重新问一遍成本很高。归档把它们变成可检索的本地文件，并接入 Harness 的技能系统。

## 结构

| 路径 | 内容 | 生成方式 |
|---|---|---|
| `context-digest.md` | 按工作流归纳的项目现状、关键决策、未完成与风险清单，以及 104 个人工会话的主题索引 | 模型阅读 `notes/` 后撰写 |
| `session-index.md` | 人工会话表格（主题、工作区、轮次、工具调用、会话 id），含自动会话说明 | 由 `notes/` 与会话扫描合并 |
| `session-index.json` | 同上，机读版本，记录每次会话的元数据与 `kind` | 脚本扫描 |
| `session-notes.json` | 104 个人工会话的结构化摘要（`title` / `summary` / `work` / `decisions` / `openItems` / `systems`） | 由 `notes/*.json` 合并 |
| `notes/batch-*.json` | 分批生成的原始结构化摘要 | 模型逐批阅读会话 brief |
| `codex-originals/` | Codex 原始配置：`config.toml`、`rules/default.rules`、`skills/grilling`、`skills/grill-me` | 原样复制 |
| `tools/import-codex-archive.js` | 重新扫描 `~/.codex/sessions` 并生成索引与 briefs 的脚本 | 手写 |

## 数据口径

- **245 个会话**：扫描 `C:\Users\asus\.codex\sessions` 全部文件，含 `.jsonl.zst` 压缩包（最大的单个会话 674 MB）。
- **104 个人工会话**：有人类需求的会话，覆盖 2026-09-11 至 2026-11-10。
- **141 个自动会话**：Codex 的 Guardian review、请求评估等内部轮次，没有人类需求，不含项目上下文，只保留在 `session-index.json` 里。
- 会话按工作区分布：`ProjectAscend/Content` 45、`FluidNinjaLIVE` 20、`ProjectAscend/Combat` 20、`JoJoEngine` 13 等。

## 可信度约定

归档里的结论分三档，引用时必须区分：

1. **已编译并通过测试** —— 有构建或自动化测试证据。
2. **仅静态检查/未编译** —— 只做了代码审查或语法检查。
3. **实机验证通过** —— 有 PIE 或人工试玩证据。

大量 `openItems` 是「待实机验证」。不要因为归档说「已实现」就认为已验收。

## DeepSeek Harness 集成

导入后接入了三处：

1. **会话列表**：`Tools/dsh-codex-session-import` 插件把 Codex rollout 转成 DSH 存储会话（已导入 130 个，写入 `~/.dsh-beta/sessions/--D-JoJoEngine-ProjectAscend--/session-codex-*`），并在 `~/.dsh-beta/storages/workspace.json` 里登记到 ProjectAscend 工作区。会话列表在启动时读取，改完需要重启 DSH 才能看到；若重启后发现列表没变，用 `Tools/应用并启动.bat` 在启动前重新登记。
2. **技能插件** `Tools/dsh-skill-codex-import`（已安装到 desktop profile），注册两个技能：
   - `codex-archive`：教代理怎么检索这份归档。
   - `grilling`：从 Codex 移植的拷问式设计流程。
3. **工作区约定**：`AGENTS.md` 增加一条，要求接手系统前先读 `context-digest.md`。

`codex-originals/rules/default.rules` 是 Codex 自己的命令审批白名单（允许 Build.bat、RunEditorPython.py 等三条命令），**不会**自动变成 Harness 的权限配置；需要的话单独配置 Harness 的授权策略。

## 重新生成

```bash
node Docs/CodexImport/tools/import-codex-archive.js          # 重扫会话，更新 session-index.json / session-index.raw.md
node Docs/CodexImport/tools/import-codex-archive.js --briefs # 同时重建 briefs，供模型重新生成 notes
```

脚本只做机械提取；`notes/` 与 `context-digest.md` 是模型产物，需要重新跑一遍摘要流程才能更新。

## 已知限制

- 会话原文里有些中文以乱码形式存储（Codex 侧编码问题），摘要是按语义重写的，不受影响。
- `notes/` 的摘要按批次生成，个别批次对同一件事的描述详略不一；以 `context-digest.md` 的归纳为准。
- 归档不含 Codex 的 `auth.json` 等凭据文件，只保留了 `config.toml`。
