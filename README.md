# MiuiHome Dock10（Zygisk Next 模块）

解锁小米桌面（MiuiHome / HyperOS Rust Runtime）底栏（Dock）的图标数量限制，
默认容量 5，解锁后可放 10 个（实际为“不限制”，至少 10 个），并会自动按数量收缩排布。

- 适用：arm64，MiuiHome 8.01.03.338（已实测）
- 依赖：Zygisk Next（KernelSU / APatch），桌面由 `/system_ext/bin/hyos_spawner` 拉起
- 注入方式：`zn_modules.txt` 指定注入 hyos_spawner，模块随进程继承到 `com.miui.home`

## 安装

1. 把 `out/MiuiHomeDock10.zip` 用 KernelSU 管理器安装；或手动：
   - `lib/arm64-v8a/libdock10.so` → `/data/adb/modules/eta_dock10_338/lib/arm64-v8a/`
   - `module.prop` / `zn_modules.txt` / `action.sh` / `customize.sh` / `values.txt` → `/data/adb/modules/eta_dock10_338/`
2. 重启手机（或重启 `hyos_spawner` / 桌面）生效。

## 兼容最新版本

地址没有写死。模块每次启动时：

1. 在 libapp.so 的可执行段里按指令模式定位锚点
   （`calculatePositionX` 里 `BL` + `0xd37ff801/0x93417c30/0x1e620200/ldd/0x1e601822`）；
2. 用当前版本的相对偏移推算其余 7 个控制点，并逐个校验原始指令；
3. 校验通过 → 用动态地址；失败 → 回退到 801030338 的硬编码表；
4. 打好补丁后每 0.5s 巡检，被系统还原时自动重打。

所以桌面版本更新后，只要这 8 个模式还在（整体位移也能适应），模块会自动跟随；
若模式本身变化，只需更新 `main.cpp` 里的 `HARD/OLD/REP/DELTA` 表。

## 构建

```sh
./build.sh          # 产物：out/libdock10.so、out/MiuiHomeDock10.zip
```

## 调试

```sh
logcat -s EtaDock10
cat /data/user_de/0/com.miui.home/files/eta_dock10.log
```
