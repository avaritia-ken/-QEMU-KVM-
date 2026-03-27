# Screenshot Asset Guide

> Language: [中文](./screenshots.md) | **English**

Scope: screenshot directories, naming rules, and update flow.

---

## 1. Directories

### `docs/assets/`

Stores screenshots used directly in the README and docs.

- stable filenames
- presentation-ready output
- keep the order aligned with the README when possible

### `docs/p/`

Stores raw screenshots.

- keeps the original captures
- makes recropping, recompression, and replacement easier
- maps one-to-one to the release-ready screenshots

---

## 2. Naming rules

### 2.1 Release-ready screenshots

Format:

```text
docs/assets/omnivm-qt-<index>-<scene>.png
```

Examples:

```text
docs/assets/omnivm-qt-01-overview.png
docs/assets/omnivm-qt-02-actions-menu.png
```

### 2.2 Raw screenshots

Format:

```text
docs/p/omnivm-qt-<index>-<scene>-raw.png
```

Examples:

```text
docs/p/omnivm-qt-01-overview-raw.png
docs/p/omnivm-qt-02-actions-menu-raw.png
```

### 2.3 Field meanings

- `omnivm`: project prefix
- `qt`: screenshot from the Qt desktop app
- `<index>`: fixed two-digit order used in the README
- `<scene>`: short stable English slug such as `overview` or `actions-menu`
- `raw`: original capture

---

## 3. Current screenshot inventory

| Index | Scene | Release-ready | Raw |
| --- | --- | --- | --- |
| 01 | Main overview | `docs/assets/omnivm-qt-01-overview.png` | `docs/p/omnivm-qt-01-overview-raw.png` |
| 02 | Top actions menu | `docs/assets/omnivm-qt-02-actions-menu.png` | `docs/p/omnivm-qt-02-actions-menu-raw.png` |
| 03 | Instance creation wizard | `docs/assets/omnivm-qt-03-create-wizard.png` | `docs/p/omnivm-qt-03-create-wizard-raw.png` |
| 04 | Android boot view | `docs/assets/omnivm-qt-04-android-boot.png` | `docs/p/omnivm-qt-04-android-boot-raw.png` |
| 05 | Android welcome screen | `docs/assets/omnivm-qt-05-android-welcome.png` | `docs/p/omnivm-qt-05-android-welcome-raw.png` |

---

## 4. Update flow

When adding or replacing screenshots:

1. put the raw capture into `docs/p/`
2. rename it using the standard pattern
3. place the cropped / compressed presentation version into `docs/assets/` if needed
4. update:
   - `README.md`
   - `README.en.md`
   - `docs/screenshots.md`
   - `docs/screenshots.en.md`

---

## 5. Rules for changes

### Replacing an existing scene

- keep the same index
- keep the same scene slug

That keeps README links stable.

### Adding a new scene

- use the next available index
- keep the scene slug short and stable

Example for a future settings page:

```text
docs/assets/omnivm-qt-06-settings.png
docs/p/omnivm-qt-06-settings-raw.png
```

---

## 6. Relationship to the README

README keeps only the core screenshots.

This guide keeps:

- the full screenshot inventory
- naming rules
- update rules

As the screenshot set grows, expand this guide and keep the README short.
