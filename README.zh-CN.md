# Seam

[English](README.md) | **简体中文**

**一种键盘，两种语言，无需手动切换。**

想写中文就打拼音，想写英文就继续打。Seam 是一款面向 Windows 10/11 的实验性本地输入法，基于原生 Windows 文本服务框架（TSF），让英语和不带声调的拼音可以在同一句话中连续输入，并结合上下文判断你的表达意图。

[下载 Seam 4.1 Beta 4（Windows）](https://github.com/yshao641-eng/Seam/releases/tag/v4.1.0-beta.4) · [完整使用指南](ime/packaging/Read%20me.txt) · [测试报告](ime/EVALUATION.md)

## 输入体验

| 键入 | 测试编辑器中的结果 |
| --- | --- |
| `nihaowoaini` | 你好我爱你 |
| `a` / `le` / `quzikuang` | 啊 / 了 / 取字框 |
| `xi'an` / `xianshiwodeguxiang` | 西安 / 西安是我的故乡 |
| `wojintianyoumeeting` | 我今天有 meeting |
| `i dont want to eat shuijiao` | I don't want to eat 水饺 |
| `shade` | 默认英文，提供「啥的」候选 |

## 4.1 Beta 4

- **轻点 Shift**：确认当前文字并收起固定宽度的输入提示，不额外插入空格。
- **轻点 Ctrl**：打开纠错面板，可按字、词或拖选范围更正，空格键选择候选。
- **上下文感知**：结合当前文本中的上下文进行中英文判断，默认开启。
- **本地处理**：无需账号、API 密钥或联网；明确保存的词语和设置储存在本机。
- **原生界面**：支持深色模式，采用 Phosphor Icons 与改编的 Nature 配色。

![纠错界面](ime/assets/review.png)

## 安装与使用

1. 在 Windows 的语言设置中添加「中文（简体，中国）」与基本输入。
2. 已安装旧版时，先切换输入法并按照[使用指南](ime/packaging/Read%20me.txt)备份词条，再卸载旧版、重启 Windows。卸载可能清除当前账号保存的词条与设置。
3. 下载可信的安装程序并运行；此测试版未签名，注册输入服务需要管理员权限。
4. 使用 Win + 空格选择 Seam，先在空白文档测试 `nihao`。

Ctrl 打开修改面板；Esc 恢复当前输入；Ctrl + Shift + F11 切换输入提示；更多快捷键及用法见[完整指南](ime/packaging/Read%20me.txt)。

## 架构与验证

- `ime/`：原生 C++ 输入引擎、TSF 服务、Windows 界面、构建和回归测试。
- `resources/`：本地模型与词典资源、数据来源和生成工具。
- [构建说明](ime/README.md) · [测试报告](ime/EVALUATION.md) · [第三方声明](THIRD_PARTY_NOTICES.txt) · [资源许可证](RESOURCES.md)。

本版本通过 **1,374 项自动化检查**，并在 Wine 模拟环境中测试了输入及安装流程。测试结果不代表任意输入的准确率。原生 Windows 上的 Word、Firefox 和其他应用兼容性还需实机验证。输入法可能误判语言或词义；私密字段的识别取决于宿主应用，在输入敏感信息时建议切换回常规输入法。

## 项目愿景

让中文和英文不再是两种必须手动选择的键盘模式，而是一段自然、连续的表达过程。如果你也在意双语输入体验，欢迎点亮 Star，关注项目进展并提交可复现的匿名输入示例。
