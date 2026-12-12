// 重新生成 Codex 会话归档索引。
//
// 用法：node import-codex-archive.js
// 依赖：Node.js 22+（需要 zlib zstd 解压，用于读取 .jsonl.zst 会话）
//
// 做两件事：
//   1. 扫描 %USERPROFILE%\.codex\sessions 下全部会话（含 .zst），提取元数据与人工消息
//   2. 写出 session-index.json / session-index.md
//
// 结构化摘要（notes/*.json）与 context-digest.md 由模型阅读 briefs 后生成，本脚本不负责。
// 需要重新生成 briefs 时，用 --briefs 参数，输出到 ./briefs。

const fs = require('fs')
const path = require('path')
const zlib = require('zlib')
const readline = require('readline')

const ROOT = path.join(process.env.USERPROFILE, '.codex', 'sessions')
const OUT = __dirname
const BRIEFS = path.join(OUT, 'briefs')
const wantBriefs = process.argv.includes('--briefs')

function textOf(payload) {
  if (!payload || payload.type !== 'message') return null
  const parts = []
  for (const c of payload.content || []) if (c && c.text) parts.push(c.text)
  const t = parts.join('\n').trim()
  return t || null
}

function collect(dir, files = []) {
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const p = path.join(dir, entry.name)
    if (entry.isDirectory()) collect(p, files)
    else if (entry.name.endsWith('.jsonl') || entry.name.endsWith('.jsonl.zst')) files.push(p)
  }
  return files
}

async function readSession(file) {
  const isZst = file.endsWith('.zst')
  const stat = fs.statSync(file)
  let stream = fs.createReadStream(file)
  if (isZst) stream = stream.pipe(zlib.createZstdDecompress())
  const rl = readline.createInterface({ input: stream, crlfDelay: Infinity })
  const rec = {
    id: path.basename(file).replace(/\.jsonl(\.zst)?$/, ''),
    startedAt: stat.mtime.toISOString(),
    cwd: '',
    roots: [],
    sizeMB: +(stat.size / 1e6).toFixed(2),
    zst: isZst,
    turns: 0,
    toolCalls: 0,
    userMsgs: [],
    assistantMsgs: [],
  }
  for await (const line of rl) {
    if (line.includes('"type":"session_meta"')) {
      try {
        const meta = JSON.parse(line).payload || {}
        rec.startedAt = meta.timestamp || rec.startedAt
        rec.cwd = meta.cwd || ''
        rec.roots = meta.runtime_workspace_roots || []
      } catch {}
      continue
    }
    if (line.includes('"type":"task_started"')) rec.turns++
    if (!line.includes('"response_item"')) continue
    let o
    try { o = JSON.parse(line) } catch { continue }
    const p = o.payload || {}
    if (p.type === 'function_call' || p.type === 'custom_tool_call') rec.toolCalls++
    const text = textOf(p)
    if (!text) continue
    if (p.role === 'user') {
      if (text.startsWith('<environment_context>') || text.startsWith('# AGENTS.md instructions')) continue
      rec.userMsgs.push(text)
    } else if (p.role === 'assistant') {
      rec.assistantMsgs.push(text)
    }
  }
  rl.close()
  stream.destroy()
  return rec
}

function workspaceOf(cwd) {
  if (!cwd) return '未知'
  if (cwd.startsWith('D:\\JoJoEngine\\FluidNinjaLIVE')) return 'FluidNinjaLIVE'
  const m = /^D:\\JoJoEngine\\ProjectAscend(\\[^\\]+)?/.exec(cwd)
  if (m) return m[1] ? `ProjectAscend${m[1].replace(/\\/g, '/')}` : 'ProjectAscend'
  if (cwd.startsWith('D:\\JoJoEngine')) return 'JoJoEngine'
  return '其他'
}

function isAutomated(rec) {
  const first = (rec.userMsgs[0] || '').trim()
  if (!rec.userMsgs.length) return true
  return first.startsWith('The following is the Codex agent history')
}

function clean(s) {
  return String(s || '')
    .replace(/\r/g, '')
    .replace(/<environment_context>[\s\S]*?<\/environment_context>/g, '')
    .replace(/<external_codex_apps_open_page>[\s\S]*?<\/external_codex_apps_open_page>/g, '')
    .replace(/\n{3,}/g, '\n\n')
    .trim()
}

;(async () => {
  const files = collect(ROOT).sort((a, b) => fs.statSync(b).mtime - fs.statSync(a).mtime)
  const sessions = []
  for (const file of files) sessions.push(await readSession(file))

  const records = sessions.map((r) => ({
    id: r.id,
    startedAt: r.startedAt,
    cwd: r.cwd,
    workspace: workspaceOf(r.cwd),
    roots: r.roots,
    sizeMB: r.sizeMB,
    zst: r.zst,
    turns: r.turns,
    toolCalls: r.toolCalls,
    userMsgCount: r.userMsgs.length,
    kind: isAutomated(r) ? 'automated' : 'user',
    firstRequest: clean(r.userMsgs[0] || '').replace(/\s+/g, ' ').slice(0, 400),
  })).sort((a, b) => b.startedAt.localeCompare(a.startedAt))

  fs.writeFileSync(path.join(OUT, 'session-index.json'),
    JSON.stringify({ generatedAt: new Date().toISOString(), source: ROOT, count: records.length, sessions: records }, null, 1))

  const user = records.filter((r) => r.kind === 'user')
  const lines = [
    '# Codex 会话归档索引（原始扫描结果）',
    '',
    `- 来源：\`${ROOT}\``,
    `- 扫描时间：${new Date().toISOString().slice(0, 19).replace('T', ' ')}`,
    `- 会话总数：${records.length}，其中人工会话 ${user.length}，自动会话 ${records.length - user.length}`,
    '- 人工会话的结构化摘要见 `notes/*.json` 与 `session-notes.json`；归纳文档见 `context-digest.md`',
    '',
    '> 注意：此文件是脚本的机械输出，可能被下一次扫描覆盖。人工整理版本的口径以 `context-digest.md` 为准。',
    '',
    '## 人工会话',
    '',
    '| 日期 | 工作区 | 轮次 | 工具 | 首条需求 | 会话 id |',
    '|---|---|---:|---:|---|---|',
  ]
  for (const r of user) {
    lines.push(`| ${r.startedAt.slice(0, 10)} | ${r.workspace} | ${r.turns} | ${r.toolCalls} | ${r.firstRequest.replace(/\|/g, '\\|').slice(0, 100)} | \`${r.id.slice(-12)}\` |`)
  }
  lines.push('', '## 自动会话', '')
  lines.push(`另有 ${records.length - user.length} 个 Codex 内部自动轮次（Guardian review / 请求评估），无人类需求，明细在 \`session-index.json\` 中按 \`kind: "automated"\` 过滤。`)
  fs.writeFileSync(path.join(OUT, 'session-index.raw.md'), lines.join('\n'))

  if (wantBriefs) {
    fs.rmSync(BRIEFS, { recursive: true, force: true })
    fs.mkdirSync(BRIEFS, { recursive: true })
    const manual = sessions.filter((r) => !isAutomated(r))
    let n = 0
    for (let i = 0; i < manual.length; i += 7) {
      n++
      const chunk = manual.slice(i, i + 7)
      const out = [`# 批次 ${n}，共 ${chunk.length} 个会话`, '']
      for (const r of chunk) {
        out.push('---', `## 会话 ${r.id}`, '', `- 开始时间：${r.startedAt}`, `- 工作目录：${r.cwd}`,
          `- 规模：${r.sizeMB}MB，轮次 ${r.turns}，工具调用 ${r.toolCalls}`, '', '### 用户需求', '')
        const users = r.userMsgs.map(clean).filter(Boolean)
        const pick = users.length <= 10 ? users : [...users.slice(0, 8), ...users.slice(-2)]
        pick.forEach((u, k) => { out.push(`**U${k + 1}**: ${u.slice(0, 900)}`, '') })
        out.push('### 助手最终回复', '')
        out.push((clean(r.assistantMsgs[r.assistantMsgs.length - 1] || '') || '(无)').slice(0, 2200), '')
      }
      fs.writeFileSync(path.join(BRIEFS, `batch-${String(n).padStart(2, '0')}.md`), out.join('\n'))
    }
    console.log(`briefs 写入 ${BRIEFS}（${n} 个批次）`)
  }

  console.log(`完成：${records.length} 个会话，人工 ${user.length} 个`)
})()
