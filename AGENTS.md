# AI 部署与维护指南

部署或修改本项目前，完整阅读 `docs/AI_DEPLOYMENT.md` 和 `docs/TROUBLESHOOTING.md`。

关键约束：

- 不把蓝牙地址、录音、日志中的个人信息或本机 `devices.env` 提交到仓库。
- 未经用户明确同意，不使用 sudo、删除配对、重启桌面或推送 GitHub。
- 不把“已在 Ubuntu 22.04 + IBus 验证”写成“已在 24.04/26.04 或 Fcitx 5 验证”。
- 系统虚拟麦克风是实验功能，默认关闭；有杂音报告时不得宣称已解决。
- 完成修改后运行 `scripts/install.sh --build-only`、`bash -n` 和上游 Cargo 测试。
