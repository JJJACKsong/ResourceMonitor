# 在其他电脑上运行

本分支基于上游开发版，面向 Windows x64。程序没有数字签名。请使用本仓库的 build-local.ps1 编译，或使用自己保存的便携包。上游发布的安装程序不包含本分支的改动。

## 运行主程序

1. 如果拿到的是便携包，请把整个目录解压到固定位置，保留 dist 和 sensor 的相对位置。如果拿到的是源码，请先按下方命令编译。
2. 以普通用户启动 dist\ResourceMonitor.exe。它会接替已在运行的同名监控条。右键选择 Start with Windows 即可开启当前用户登录自启。
3. GPU 读数可能需要几秒钟出现。NVIDIA 优先使用 NVML，其他显卡依赖 Windows 驱动提供的 WDDM 数据。没有可用温度时会隐藏温度字段。CPU 占用按忙碌时间计算。

## 从源码构建

在仓库根目录打开 64 位 PowerShell 7，指定 LLVM-MinGW x64 UCRT 的 bin 目录。若已加入 PATH，可省略 -Bin 和路径。窗口测试需要交互式 Windows 桌面。

```powershell
./build-local.ps1 -Bin 'C:\path\to\llvm-mingw\bin' -Test
```

## 可选的 Ryzen 封装温度

助手仅适用于 AMD Family 19h，已在 Ryzen 7 5700X 上验证过温度采集。其他型号未经验证。Intel 或不兼容设备请跳过此节。主程序无需此助手即可运行。此包不安装驱动，助手依赖目标机已安装的 PawnIO 及其默认目录中的 PawnIOLib.dll。

先在主程序右键菜单选择 Enable CPU temperature (UAC) 试读。确认读数正常后退出监控条，等助手退出，再重新打开主程序。如果需要自动启动助手，请用同一登录用户的管理员权限打开 64 位 PowerShell 7，在解压目录或仓库根目录运行下列命令。请先核对来源。下面的哈希用于核对复制前后的文件一致性。

```powershell
$hash = (Get-FileHash .\dist\RyzenTemp.exe -Algorithm SHA256).Hash
.\sensor\install-logon.ps1 -ExpectedHash $hash
```

脚本会把助手复制到系统 Program Files 下的 ResourceMonitor Local Sensor 目录，并注册当前用户登录时以最高权限启动的同名用途任务 ResourceMonitor Local Ryzen Temperature。仅助手使用管理员权限。它等待监控条最多 120 秒，主程序退出时也会退出。手动重开主程序后，可在任务计划程序中再次运行该任务。

## 更新或停用

- 同步源码时在干净的 main 分支运行 git pull --ff-only，然后重新编译。便携包用户可退出主程序后替换 dist 文件。自启路径改变时需重新设置。
- 计划任务使用独立的受保护副本。更新仓库不会替换它。脚本拒绝覆盖已有目录或任务。如需更新助手，请先退出主程序，在任务计划程序中删除上述任务，核对并移除旧的 ResourceMonitor Local Sensor 专用目录，再用新版本重新注册。
- 仅停用自启时，取消主程序的 Start with Windows 并在任务计划程序禁用上述任务即可。
- 本分支未启用自动同步。登录任务和驱动需要在每台设备上单独配置。

# ResourceMonitor Local

This unsigned local fork is based on 22c9058. It uses the Windows message font and GDI.
The main meter runs at normal integrity. Windows logon startup is controlled by Start with Windows.

## Sensors

- CPU load uses GetSystemTimes busy time, which can differ from frequency-adjusted processor utility.
- On this Radeon system the meter queries WDDM adapter temperature and the busiest engine on that adapter. GPU process details still use PDH. NVML remains available on NVIDIA.
- The optional RyzenTemp.exe is for the Ryzen 7 5700X on the test PC. The Windows task ResourceMonitor Local Ryzen Temperature launches the protected helper when the installing user signs in. It waits up to 120 seconds for the meter. The right-click command is a manual fallback after exiting and reopening the meter. It requires the existing PawnIO installation under the system Program Files directory in PawnIO. No driver is installed by this build.
- The helper embeds the upstream AMDFamily17 module (see third_party/pawnio/COPYING). It reads only the package sensor every 1.5 seconds. A PID-specific shared mapping contains temperature and a heartbeat. Stale readings are hidden. The helper exits when the meter closes. Only the helper runs elevated. Disable its task in Task Scheduler to turn off automatic temperature collection. The task runs the installed copy in Program Files, so rebuilding the local project does not change its executable.
- The optional RM_WMI_TEMP environment setting selects the original WMI worker instead of the local helper.

## Build

Use PowerShell 7 and LLVM-MinGW x64 UCRT (tested with 20261215).

    ./build-local.ps1 -Bin C:\path\to\llvm-mingw\bin -Test

The layout test requires an interactive Windows desktop. Keep the dist executables and the PawnIO license together. Launch ResourceMonitor.exe first.
