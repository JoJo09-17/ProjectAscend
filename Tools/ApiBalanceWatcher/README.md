# API 余额监控（桌面粉悬浮挂件）

挂在桌面上的 DeepSeek API 余额小挂件。**纯 Python 标准库实现，不需要 pip 装任何东西。**

```
┌──────────────────────────┐
│ ● DeepSeek 余额   ✕ 刷新 │
│ ¥128.60                  │
│ 刚刚更新        api.deepseek.com │
└──────────────────────────┘
```

## 快速开始

1. 双击 `启动余额挂件.bat`（无控制台窗口；排查问题用 `启动余额挂件(调试).bat`）
2. 右键挂件 → **设置…** → 填入 API Key → **测试连接** → **保存**
3. 拖动到顺手的位置即可，位置会记住

首次运行没有 Key 时，挂件会显示"未配置 API Key"，不会崩。

## 交互

| 操作 | 效果 |
| --- | --- |
| 左键拖动 | 移动挂件，松手后自动记忆位置 |
| 左键单击 | 立即刷新 |
| 双击 | 折叠 / 展开（折叠成 `● ¥128.60` 胶囊） |
| 右键 | 菜单：刷新、折叠、透明度、主题、置顶、开机自启、设置、关于、退出 |
| 悬停 0.5 秒 | 显示充值 / 赠送明细、接口地址 |
| F5 / Esc | 刷新 / 退出 |

## 状态颜色

| 颜色 | 含义 |
| --- | --- |
| 绿 | 余额正常 |
| 黄 | 低于"低余额提醒"阈值，状态栏提示"偏低" |
| 红 | 低于"严重告急"阈值，或接口返回 `is_available=false`（余额不足已停用） |

接口请求失败时不会丢数据：挂件继续显示上一次成功获取的余额，状态栏改为"**离线 · 上次数据**"，并按 30s → 1m → 2m → 5m → 10m → 15m 退避重试，任意一次成功立刻恢复原刷新间隔。

## 配置

配置文件 `settings.json`（与 `main.py` 同目录，右键菜单"打开配置目录"可直达）。

| 键 | 默认 | 说明 |
| --- | --- | --- |
| `api_key` | 空 | DeepSeek API Key |
| `base_url` | `https://api.deepseek.com` | 自建反代 / 网关改这里 |
| `refresh_seconds` | 60 | 刷新间隔，15 秒 ~ 1 小时 |
| `timeout_seconds` | 15 | 单次请求超时 |
| `low_threshold` | 10 | 偏低阈值（按主币种金额比较） |
| `critical_threshold` | 3 | 告急阈值 |
| `opacity` | 0.94 | 不透明度 0.35 ~ 1.0 |
| `theme` | dark | `dark` / `midnight` / `light` |
| `always_on_top` | true | 窗口置顶 |
| `start_collapsed` | false | 启动即为折叠态 |
| `show_quit_button` | true | 是否显示标题栏的 ✕ |
| `window_x` / `window_y` | null | 上次位置，自动写入 |

环境变量优先级高于配置文件：

```bat
set DEEPSEEK_API_KEY=sk-xxxxxxxx
set DEEPSEEK_BASE_URL=https://my-proxy.example.com
set APIBALANCE_CONFIG=D:\some\where\settings.json
```

## 安全说明

- `api_key` 以**明文**保存在 `settings.json`，仅存本机；该文件已在 `.gitignore` 中排除，**不要提交**。
- 介意明文落盘的话，改用环境变量 `DEEPSEEK_API_KEY`，并把配置文件里的 `api_key` 留空。
- 挂件只请求 `GET {base_url}/user/balance` 一个接口，不发任何其他数据。

## 实现说明

- 接口：`GET /user/balance`，`Authorization: Bearer <key>`，解析 `is_available` 与 `balance_infos[]`
  （文档：<https://api-docs.deepseek.com/api/get-user-balance>）
- 网络请求走 `urllib.request`，失败全部折叠成分类错误（鉴权 / 限流 / 服务端 / 超时 / 网络 / 解析），
  界面上直接给中文提示并带上服务端返回的 message。
- 请求在后台线程执行，结果经 `queue.Queue` 回主线程消费 —— 不跨线程碰 Tk 对象。
- 无边框窗口用 `overrideredirect` + Win32 `SetWindowRgn` 圆角 + DWM 深色标题栏；
  高度按内容自适应，切换折叠态和出现第二币种时会重新贴合。
- 开机自启 = 在"启动"文件夹创建一个指向 `pythonw.exe main.pyw` 的快捷方式（菜单里可取消）。

## 目录结构

```
ApiBalanceWatcher/
├── main.pyw / main.py          入口（无控制台 / 带控制台）
├── 启动余额挂件.bat             日常启动
├── 启动余额挂件(调试).bat        带控制台启动
├── settings.json              本机配置（首次保存后生成，不入库）
├── apibalance/
│   ├── client.py              余额接口客户端与错误分类
│   ├── config.py              配置加载 / 校验 / 原子落盘
│   ├── theme.py               三套配色与字体
│   ├── winapi.py              DPI、圆角、模糊、工作区
│   ├── ui.py                  悬浮挂件主界面
│   └── settings_ui.py         设置对话框
└── tests/
    ├── selftest.py            单元测试
    ├── gui_smoke.py           实机 GUI 冒烟测试（含截图）
    ├── launch_check.py        启动链路验证（用 pythonw 真拉一遍生产入口）
    ├── mock_server.py         模拟余额接口（含各种错误码）
    ├── capture.py             无第三方依赖的窗口截图
    └── run_all.py             一键跑全部测试
```

## 测试

```bat
python tests\run_all.py
```

- 单元测试（25 项）覆盖响应解析、脏数据容错、401/429/500/超时/连接被拒/非 JSON 等错误分类、
  退避阶梯、阈值分档、配置越界收敛与落盘回读。
- GUI 冒烟测试会真的拉起挂件，跑完整刷新链路，校验金额渲染、状态颜色、折叠尺寸、
  拖动位置记忆、多币种换行、离线降级、设置窗保存回灌，并在 `tests_shots/` 留截图。
- 启动链路验证用 `pythonw main.pyw` 起真进程，确认窗口出现、几何尺寸与 DPI 缩放一致、
  未配置 Key 时错误态正常且不崩、退出后配置落盘。

想验证真实接口（会用掉一次真实请求，不写任何文件、不打印 Key）：

```bat
set DEEPSEEK_API_KEY=sk-xxxxxxxx
python tests\real_api_check.py
```

## 已知限制

- Windows 专用（依赖 Win32 圆角 / DWM / 启动文件夹）。非 Windows 下逻辑部分仍可用，但界面会退化为直角无边框窗口。
- 设置窗里的两个下拉框（刷新间隔、主题）用的是 Tk 原生控件，在深色主题下会是系统浅色外观。
- 只有 DeepSeek 走的是官方余额接口；若把 `base_url` 指向其他厂商，需要该网关本身兼容
  `/user/balance` 的返回格式。
