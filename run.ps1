# 从 Windows PowerShell 一键运行 NeuMiniOS
#
# 为什么需要这个脚本：
#   NeuMiniOS 只能在 Linux 上跑（run 用的是 fork），Windows 里没有 make，
#   也没有 ./neuromini 这种可执行文件。所以这个脚本做的事就是：
#   进 WSL → cd 到项目 → make → 启动程序。
#
# 用法（在 PowerShell 里）：
#   powershell -NoProfile -ExecutionPolicy Bypass -File .\run.ps1
# 或者直接：
#   .\run.ps1
#
# 如果你想自己敲命令，等价的写法是：
#   wsl
#   cd "/mnt/d/operation system/NeuMiniOS"
#   make
#   ./neuromini

$projectLinuxPath = "/mnt/d/operation system/NeuMiniOS"

wsl -e bash -lc "cd '$projectLinuxPath' && make && ./neuromini"
