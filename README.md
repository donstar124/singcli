# singcli

一个管理 [sing-box](https://sing-box.sagernet.org/) 配置的命令行工具。

> **⚠️ 开发中 / 半成品**
>
> 这个项目目前还**不能正常使用**,仓库当网盘使的。
> 现在只有底层模块和单元测试,命令行入口还只是把配置文件路径打印出来。
> 接口、目录结构和实现随时可能变动,请勿用于生产环境。

## 当前状态

| 模块 | 状态 | 说明 |
| --- | --- | --- |
| `mem` | ✅ 基本完成 | 动态缓冲区 `Buffer`:创建、扩容、追加、插入、切片、收缩 |
| `path_util` | ✅ 基本完成 | 解析 sing-box 配置文件路径(遵循 XDG 规范) |
| `fetcher` | 🟡 可用但待完善 | 从本地文件或 URL 拉取配置,支持 libcurl |
| `sb_config` | 🟡 可用但待完善 | 基于 yyjson 和 sing-box 做配置解析与字段检查 |
| 命令行入口 | 🚧 原型 | 目前只打印配置文件路径 |

## 计划中的功能

- `singcli pull <url|file>`:拉取配置,校验后保存到 `current.json`
- `singcli check`:校验当前配置(计划直接调用 `sing-box check`)
- `singcli run`:用当前配置启动 sing-box
- 多配置(profile)管理与切换
- 节点延迟测试、节点切换
- 订阅自动更新、进程状态查看

## 配置文件路径

与 sing-box 配置相关的路径按以下顺序解析:

1. `$XDG_CONFIG_HOME/singcli/current.json`
2. 若 `XDG_CONFIG_HOME` 未设置或为空,则使用 `$HOME/.config/singcli/current.json`

## 构建

### 依赖

- C 编译器,支持 C23
- CMake(当前 `CMakeLists.txt` 要求 4.4 及以上)
- libcurl 开发库
- 运行期(后续):`sing-box`

## 第三方库

- [yyjson](https://github.com/ibireme/yyjson) 0.13.0:JSON 解析,源码直接内置于仓库
- [libcurl](https://curl.se/libcurl/):HTTP 请求,通过 CMake `find_package(CURL)` 引入

## 许可证

本项目基于 [MIT License](LICENSE) 开源,Copyright (c) 2026 DonStar。
