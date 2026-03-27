# 截图资源说明

> 语言：**中文** | [English](./screenshots.en.md)

记录截图目录、命名规则和更新步骤。

---

## 1. 目录

### `docs/assets/`

这里放 README 和文档直接展示的截图。

- 文件名固定
- 面向展示
- 顺序尽量和 README 一致

### `docs/p/`

这里放原始截图。

- 保留原图
- 方便后续重新裁切、压缩、替换
- 和发布版截图一一对应

---

## 2. 命名规则

### 2.1 发布版截图

格式：

```text
docs/assets/omnivm-qt-<序号>-<场景>.png
```

例如：

```text
docs/assets/omnivm-qt-01-overview.png
docs/assets/omnivm-qt-02-actions-menu.png
```

### 2.2 原始截图

格式：

```text
docs/p/omnivm-qt-<序号>-<场景>-raw.png
```

例如：

```text
docs/p/omnivm-qt-01-overview-raw.png
docs/p/omnivm-qt-02-actions-menu-raw.png
```

### 2.3 字段说明

- `omnivm`：项目名前缀
- `qt`：截图来自 Qt 桌面端
- `<序号>`：按 README 展示顺序排列，固定两位数
- `<场景>`：简短英文 slug，例如 `overview`、`actions-menu`
- `raw`：原始截图

---

## 3. 当前截图清单

| 序号 | 场景 | 发布版 | 原图 |
| --- | --- | --- | --- |
| 01 | 主界面总览 | `docs/assets/omnivm-qt-01-overview.png` | `docs/p/omnivm-qt-01-overview-raw.png` |
| 02 | 顶部操作菜单 | `docs/assets/omnivm-qt-02-actions-menu.png` | `docs/p/omnivm-qt-02-actions-menu-raw.png` |
| 03 | 创建实例向导 | `docs/assets/omnivm-qt-03-create-wizard.png` | `docs/p/omnivm-qt-03-create-wizard-raw.png` |
| 04 | 安卓启动画面 | `docs/assets/omnivm-qt-04-android-boot.png` | `docs/p/omnivm-qt-04-android-boot-raw.png` |
| 05 | 安卓欢迎页 | `docs/assets/omnivm-qt-05-android-welcome.png` | `docs/p/omnivm-qt-05-android-welcome-raw.png` |

---

## 4. 更新流程

新增或替换截图时，按这个顺序做：

1. 原始截图先放到 `docs/p/`
2. 按统一规则重命名
3. 需要裁切、压缩或导出展示版时，再放到 `docs/assets/`
4. 同步更新：
   - `README.md`
   - `README.en.md`
   - `docs/screenshots.md`
   - `docs/screenshots.en.md`

---

## 5. 新增 / 替换规则

### 替换已有场景

- 保持原有序号不变
- 保持 `<场景>` slug 不变

这样 README 链接不用改，历史结构也稳定。

### 新增新场景

- 使用下一个可用序号
- 场景名保持简短、稳定

例如新增“设置页”：

```text
docs/assets/omnivm-qt-06-settings.png
docs/p/omnivm-qt-06-settings-raw.png
```

---

## 6. 和 README 的关系

README 只保留直接展示的核心截图。

本文件维护：

- 完整截图清单
- 命名规则
- 后续更新规则

截图继续增加时，优先扩展本文件，README 保持精简。
