# 截图资源说明

> 语言：**中文** | [English](./screenshots.en.md)

本文档用于统一管理 OmniVM 的 README 截图资源，包括：

1. 截图存放目录
2. 命名规则
3. 当前截图清单
4. 后续新增 / 替换截图时的维护方式

---

## 1. 目录约定

截图分为两类：

### `docs/assets/`

用于 README、文档、GitHub 页面直接展示的发布版截图。

特点：

- 文件名稳定
- 面向展示
- 应优先保持顺序一致

### `docs/p/`

用于保留原始截图。

特点：

- 保留未整理前的原图
- 方便后续重新裁切、压缩、替换
- 与发布版截图一一对应

---

## 2. 命名规则

### 2.1 发布版截图

统一格式：

```text
docs/assets/omnivm-qt-<序号>-<场景>.png
```

例如：

```text
docs/assets/omnivm-qt-01-overview.png
docs/assets/omnivm-qt-02-actions-menu.png
```

### 2.2 原始截图

统一格式：

```text
docs/p/omnivm-qt-<序号>-<场景>-raw.png
```

例如：

```text
docs/p/omnivm-qt-01-overview-raw.png
docs/p/omnivm-qt-02-actions-menu-raw.png
```

### 2.3 命名建议

- `omnivm`：项目名前缀
- `qt`：截图来自 Qt 桌面端
- `<序号>`：按 README 展示顺序排列，固定两位数
- `<场景>`：使用简短英文 slug，例如 `overview`、`actions-menu`
- `raw`：表示原始截图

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

## 4. 推荐维护流程

新增或替换截图时，建议按下面顺序操作：

1. 先把原始截图放到 `docs/p/`
2. 按统一命名改名
3. 如需裁切、压缩或导出展示版，再放到 `docs/assets/`
4. 更新：
   - `README.md`
   - `README.en.md`
   - `docs/screenshots.md`
   - `docs/screenshots.en.md`

---

## 5. 新增截图时的规则

### 替换已有场景

如果只是替换同一张图：

- 保持原有序号不变
- 保持 `<场景>` slug 不变

这样 README 链接不用改动太多，历史结构也更稳定。

### 新增新场景

如果是新增一类截图：

- 使用下一个可用序号
- 场景名尽量简短且稳定

例如新增“设置页”：

```text
docs/assets/omnivm-qt-06-settings.png
docs/p/omnivm-qt-06-settings-raw.png
```

---

## 6. 与 README 的关系

README 里保留适合直接展示的核心截图，作为项目首页预览。

本文件则用于维护：

- 完整截图清单
- 命名规范
- 后续更新规则

如果后续截图数量继续增长，建议优先在本文件扩展，而 README 只保留最重要的几张。
