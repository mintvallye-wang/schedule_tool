# 日程管理工具 (Schedule Manager)

一个基于 C / Win32 API 的本地日程管理桌面工具，Windows 原生 GUI，无需任何外部依赖。

## 功能

- **添加日程** — 日期、时间、标题、描述、优先级(1~5)
- **查看日程** — 列表展示，按日期时间排序
- **编辑日程** — 选中修改，或双击直接编辑
- **删除日程** — 带确认提示
- **搜索日程** — 按日期(YYYY-MM-DD)或关键词搜索
- **今日日程** — 一键查看当日安排
- **数据持久化** — 自动保存到 `schedule.dat`，重启不丢失

## 编译

需要 [MinGW-w64](https://www.mingw-w64.org/) 环境。

```bash
gcc -o schedule.exe schedule.c -mwindows -lcomctl32 -O2
```

或双击项目中的 `compile.bat`。

## 运行

直接双击 `schedule.exe` 即可。

## 技术说明

- 纯 Win32 API 构建，无第三方依赖
- 内部使用 UTF-16 (WCHAR) 处理文本，中文显示正常
- 文件存储采用 UTF-8 编码的二进制格式
- 支持最大 200 条日程
