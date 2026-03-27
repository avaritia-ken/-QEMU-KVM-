# 开源发布指南

> 语言：**中文** | [English](./open-source.en.md)

本文档说明如何把当前项目整理成适合上传 GitHub 的公开版本。

---

## 1. 推荐方式

直接使用：

```bash
./scripts/prepare-open-source.sh
```

它会在仓库内生成一个 **干净的公开版副本**，默认输出到：

```text
.publish/open-source/<项目名>-public-时间戳/
```

这个副本适合用于：

- 上传 GitHub
- 新建公开仓库
- 避免误带上本地运行数据、构建产物和大镜像

---

## 2. 它会排除什么

默认会排除这些不适合直接公开上传的内容：

- `.andvm/`
- `.build/`
- `.cache/`
- `.publish/`
- `.idea/` / `.vscode/`
- `docs/p/` 原始截图
- `iso/` 下的大镜像与压缩包
- `apps/desktop/node_modules`
- `apps/desktop/dist`
- `apps/desktop/src-tauri/target`

这样保留的通常是：

- 脚本源码
- Qt 工程
- 文档
- `docs/assets/` 展示用截图
- 配置模板

---

## 3. 常用用法

### 3.1 生成一个干净副本

```bash
./scripts/prepare-open-source.sh
```

### 3.2 指定公开版项目名

```bash
./scripts/prepare-open-source.sh --name OmniVM
```

### 3.3 导出后直接初始化 git

```bash
./scripts/prepare-open-source.sh --init-git
```

### 3.4 初始化 git + 自动绑定 GitHub remote

```bash
./scripts/prepare-open-source.sh \
  --init-git \
  --remote git@github.com:yourname/OmniVM.git
```

### 3.5 初始化 git + 尝试自动提交

```bash
./scripts/prepare-open-source.sh --init-git --commit
```

> 如果你的本机没有配置 `git user.name` / `git user.email`，脚本会跳过自动提交并给出提示。

---

## 4. 输出目录里会额外生成什么

脚本会自动补一个：

```text
OPEN_SOURCE_CHECKLIST.md
```

用于提醒你在真正推到 GitHub 前检查：

- LICENSE
- README 标题
- `.gitignore`
- 截图
- remote 地址

---

## 5. GitHub 推荐流程

假设脚本生成的目录是：

```text
.publish/open-source/OmniVM-public-20260327-100000/
```

推荐操作：

```bash
cd .publish/open-source/OmniVM-public-20260327-100000
git remote add origin <your-github-url>
git push -u origin main
```

---

## 6. 发布前建议检查

### 必看

- `README.md`
- `README.en.md`
- `docs/assets/`
- `.gitignore`

### 强烈建议

- 添加 `LICENSE`
- 检查项目标题、仓库名、截图命名是否一致
- 确认没有把本地运行数据和大镜像带进去

---

## 7. 与当前仓库的关系

`prepare-open-source.sh` **不会直接改造你当前工作目录为公开仓库**，而是：

- 以当前仓库为源
- 复制一份“适合公开上传”的新目录
- 在那个新目录里做 git 初始化（如果你启用了）

这样更安全，也更适合多次试验。

---

## 8. 相关文件

- 主文档：[`../README.md`](../README.md)
- 英文主文档：[`../README.en.md`](../README.en.md)
- 截图规范：[`./screenshots.md`](./screenshots.md)
- 清理文档：[`./cleanup.md`](./cleanup.md)
- 发布脚本：[`../scripts/prepare-open-source.sh`](../scripts/prepare-open-source.sh)

## 9. 发布前最终检查

推荐执行：

```bash
./scripts/check-open-source.sh
```

如果你是检查导出的公开副本，也可以：

```bash
./scripts/check-open-source.sh --path .publish/open-source/<导出目录>
```

它会帮助你发现：

- 缺失 `LICENSE`
- README 标题未统一为 `OmniVM`
- 截图资源缺失
- `.gitignore` 规则不完整
- 仍残留本地运行目录或大镜像

