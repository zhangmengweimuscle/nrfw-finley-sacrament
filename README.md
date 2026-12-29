# 芬利回圣城 · Finley in Sacrament

**让《恶意不息》Open Beta 的芬利回到 Sacrament 旧店，不再满地图随机刷新。**

![Version](https://img.shields.io/badge/version-v0.1.0-blue)
![Game Build](https://img.shields.io/badge/game%20build-37081-orange)
![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey)

**[⬇ 下载最新版](https://github.com/zhangmengweimuscle/nrfw-finley-sacrament/releases/latest)** · **[报告问题](https://github.com/zhangmengweimuscle/nrfw-finley-sacrament/issues)**

> 适用版本：Steam Open Beta / experimental 分支 **Build 37081**（Steam build 27657695），单人离线。
> 不需要 MelonLoader / BepInEx；与你原有的中文补丁可以共存。

---

## 效果展示

### 芬利回到旧店门口

![芬利出现在 Sacrament 旧店门口](screenshots/finley-sacrament.jpg)

*实机验证截图：画面右上角为“圣城”，NPC 头顶显示“芬利”，位置在旧店门口/桥边，旁边有守卫和旧告示牌。*

### 可以正常交互并打开商店

![芬利的商店交易界面](screenshots/finley-shop.webp)

*实机验证截图：在旧店与芬利交互后打开的交易界面。*

## 这个 Mod 实现了什么

- **保留原版营救流程**：存档中必须已完成无名山口牢房营救（`OpenedCellDoor`）后才会生效。
- **芬利常驻圣城**：进入 Sacrament 约 10 秒后，在旧店门口生成原版芬利商人；离开主城再回来/重读存档仍会出现在旧店。
- **关闭野外随机刷新**：experimental 版新增的 7 个野外刷新点不再作为芬利的常驻位置；当前已经激活的野外 Finley 活动也会被停用，并保持停用，不会被重新激活。
- **恢复原版商店**：可以正常打开旧版 Finley 商店交易界面。
- **不覆盖中文补丁**：Mod 使用 `winhttp.dll`，不会替换原来的 `version.dll` / `runtime_patch_delta.json`。

### 验证记录（Build 37081，2026-12-27）

| 验证项 | 结果 |
|---|---|
| 已救出芬利的存档进入 Sacrament | ✅ 通过，营救标记 bit13=1 |
| 旧店门口生成芬利并显示姓名牌 | ✅ 通过，见上方截图 |
| 与芬利交互并打开商店 | ✅ 通过，见上方截图 |
| 停用原先激活的野外刷新（B 水室管道 / The Black Trench） | ✅ 通过，活动被置为 Inactive 并保持 |
| 完全退出游戏 → 重新启动 → 读档 | ✅ 通过，旧店只有一个芬利 |
| 跨每日重置后的长时间行为 | ⚠️ 未实测 |
| 联机 / 在线王国 | ⚠️ 未测试，不建议使用 |

## 安装前准备

1. 游戏版本为 **Build 37081**，Windows x64。
2. 先关闭游戏。
3. 备份存档目录：
   `%USERPROFILE%\AppData\LocalLow\Moon Studios\NoRestForTheWicked\SavesPTR202611`
4. 检查游戏根目录是否已有其它 Mod 提供的 `winhttp.dll`；如果有，请先备份，避免覆盖其它 Mod。本 Mod 不需要 MelonLoader / BepInEx。

## 安装与使用

1. 打开 **[Releases](https://github.com/zhangmengweimuscle/nrfw-finley-sacrament/releases/latest)**，下载 `FinleySacrament_v0.1.0_Build37081.zip`。
2. 解压压缩包。
3. 在 Steam 中右键《恶意不息》→“管理”→“浏览本地文件”，打开 `NoRestForTheWicked.exe` 所在目录。
4. 将压缩包中的 **`winhttp.dll`** 和 **`finley_sacrament.ini`** 放进游戏根目录。
5. 通过 Steam 正常启动游戏；如出现 UAC 管理员确认，请点“是”。
6. 读取一个**已经救出芬利**的存档，进入 **Sacrament**，等待约 **10 秒**。
7. 前往旧芬利商店：从 Rookery 往北朝竞技场方向走，在台阶处向西下楼梯，芬利就在楼梯下方的旧门/桥边（门口通常站着持矛守卫 **Caide**，附近有旧告示牌，见上方截图）。
8. 靠近后应看到头顶名字“芬利”，按交互键即可打开商店。

> 提示：这是运行时生成的 NPC，**不会出现在地图商人图标上**，需要到旧店位置查看。

### 如何确认生效

- 进入 Sacrament 约 10 秒后，游戏目录会出现日志 `finley_sacrament_mod.log`。
- 日志中应包含类似 `[spawn] city Finley ready` 的记录。
- 旧店门口能看见“芬利”，且可以打开商店。
- 如果日志出现 `[cleanup] DoInactivateActivity` 且没有异常，说明原先激活的野外 Finley 已被停用。

## 常见问题

**Q：为什么旧店没有芬利？**
A：确认存档已经救出芬利（不是仍在无名山口牢房里的进度）；进入 Sacrament 后等约 10 秒；确认 `winhttp.dll` 和 `finley_sacrament.ini` 与 `NoRestForTheWicked.exe` 在同一目录。必要时退出后重新读档。

**Q：需要安装 MelonLoader 或 BepInEx 吗？**
A：不需要。本 Mod 是原生 `winhttp.dll` 代理；同时加载已有的 `version.dll` 中文补丁不会冲突。

**Q：芬利会显示在地图上吗？**
A：不会。动态生成的芬利没有地图图标，请直接去旧店位置。

**Q：这是实验版的新 Boss 兑换商店吗？**
A：不是。本 Mod 恢复的是旧版主城 `npcFinleyVendor` 商店（旧店交易界面），不是野外实验版的 Boss Oddity 兑换库存逻辑。

**Q：可以联机使用吗？**
A：仅针对单人离线验证；联机/共享王国未测试，不建议使用。使用时请自行备份存档。

**Q：为什么会被杀毒软件提示？**
A：`winhttp.dll` 是未签名的本地 Mod DLL，部分安全软件可能误报。请只从本仓库 Releases 下载；是否信任并放行由你自行决定。

**Q：游戏更新后还能用吗？**
A：仅适配 Build 37081。游戏更新后 IL2CPP 元数据可能变化，需要重新适配；请留意 Release 更新。

## 卸载与回滚

1. 关闭游戏。
2. 删除游戏根目录的 `winhttp.dll`、`finley_sacrament.ini`；`finley_sacrament_mod.log` 可按需删除。
3. **不要删除** `version.dll` 和 `runtime_patch_delta.json`，它们属于你原有的中文补丁。

> 注意：本 Mod 会把野外 Finley 活动设为 Inactive，这一状态可能随存档保存。卸载后如果野外暂时找不到芬利，建议恢复安装前的存档备份，或等待游戏内下一次每日刷新。安装前请务必备份存档。

## 文件说明

| 文件 | 作用 |
|---|---|
| `winhttp.dll` | Mod 本体（原生 WinHTTP 代理，加载运行时补丁） |
| `finley_sacrament.ini` | 生成位置、延迟、清理开关等配置 |
| `finley_sacrament_mod.log` | 首次运行后生成，用于排查问题 |
| `screenshots/` | 验证截图 |
| `source/` | 本次构建使用的核心源码 |
| `THIRD_PARTY_NOTICES.txt` | 第三方组件许可（MinHook） |

## 高级配置（可选）

<details>
<summary>展开查看 finley_sacrament.ini 配置项</summary>

```ini
[Finley]
enabled=1                  ; 1=启用，0=关闭
spawn_without_rescue=0     ; 1=调试：不检查营救标记也生成
cleanup_remote=1           ; 1=定时停用野外 7 个刷新活动
test_only=0                ; 1=只记录日志，不生成也不清理
spawn_delay_ticks=600      ; 进入王国后的等待帧数，600 约等于 10 秒
autotest=0                 ; 开发用，普通用户保持 0
verbose=0                  ; 1=输出详细日志
x=266.83                   ; 生成位置 X
y=67.02                    ; 生成位置 Y
z=211.49                   ; 生成位置 Z
angle=3.14159              ; 朝向
```

修改配置后需要重启游戏才会生效。除非你明确知道要做什么，否则建议保持默认值。

</details>

## 源码与许可

- `source/finley_mod.cpp`：运行时 Hook、营救条件读取、野外清理和旧店生成。
- `source/winhttp_proxy.cpp`、`source/winhttp.def`：WinHTTP 代理入口。
- `source/build.ps1`：构建脚本（Zig 0.14.1 + MinHook）。
- 第三方组件许可见 `THIRD_PARTY_NOTICES.txt`。

本 Mod 为玩家自制非官方 Mod，与 Moon Studios 无关；游戏本体及游戏资源版权归其各自权利人所有。
