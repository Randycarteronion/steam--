<!--
 * @Author: hpl404 Randycarteronion@users.noreply.github.com
 * @Date: 2026-05-10 19:20:40
 * @LastEditors: hpl404 Randycarteronion@users.noreply.github.com
 * @LastEditTime: 2026-05-10 19:28:58
 * @FilePath: \HQ_PVP\readme.md
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
-->
# HQ Remap


## 注意：
// 仅处理 Steam Remote Play 注入的按键
// 主机本地物理键盘没有此标志，直接放行
if (kb->flags & LLKHF_INJECTED) {
    // 只有 Steam 注入的键才走映射
}
它只拦截来自 Steam Remote Play 的按键（带 LLKHF_INJECTED 标志），本地物理键盘的按键会直接放行。

所以用记事本测不出效果。需要用另一台电脑通过 Steam Remote Play 连接过来，在客机端操作按键，才能看到映射

Steam Remote Play 按键重映射工具。让客机玩家用大键盘（WASD）玩，不用挤小键盘。

## 原理

Steam Remote Play 客机按键注入时会设置 `LLKHF_INJECTED` 标志，主机物理键盘没有。

```
钩子流程：

  Steam 注入 W → flags=LLKHF_INJECTED
    → 拦截 → 查表 W→UP → 注入 UP → return 1
    → 游戏看到 UP（客机玩家）

  主机按 W → flags=0
    → 无 INJECTED 标志 → 跳过
    → 游戏看到 W（主机玩家）
```

两者互不干扰，同一块键盘各玩各的。

## 配置（config.ini）

```ini
[key_map]
# 左边: 客机按的键   右边: 游戏看到的键
w = up
a = left
s = down
d = right

t = numpad4
y = numpad5
g = numpad1
h = numpad2
u = numpad6
space = numpad0
```

## 使用

1. 编译（Developer Command Prompt for VS）：
   ```
   cl /EHsc /std:c++17 /utf-8 src\main.cpp /FeHQ_Remap.exe User32.lib
   ```
2. 启动游戏 + Steam Remote Play
3. 运行 `HQ_Remap.exe`（需管理员权限，注入钩子需要）
4. 客机开始用 WASD + 字母键玩

## 退出

按 `F11`（热键可在代码里改）。
```

编译命令就是最后一行：

```
cl /EHsc /std:c++17 /utf-8 src\main.cpp /FeHQ_Remap.exe User32.lib
```

在 **Developer Command Prompt for VS** 里跑就行，生成 `HQ_Remap.exe`。


客机用户按 W
  → Steam Remote Play → SendInput(vk=0x57) → flags=LLKHF_INJECTED
  → 钩子收到: flags & LLKHF_INJECTED ✓
  → 查表: 0x57 → 0x68 (NUMPAD8)
  → g_isInjecting = true
  → InjectKey(NUMPAD8) → SendInput(vk=0x68)
  → 钩子再次收到: vk=0x68, LLKHF_INJECTED
  → g_isInjecting=true → 直接放行
  → 阻止原始 W (return 1)
  → 游戏只看到 NUMPAD8 = 客机玩家上

主机用户按 W
  → 物理键盘 → flags=0 (无 LLKHF_INJECTED)
  → 钩子跳过整个 if 块
  → 游戏正常看到 W = 主机玩家

  GitHub地址：https://github.com/Randycarteronion
