# Screenshot Asset Guide

> Language: [中文](./screenshots.md) | **English**

This document standardizes OmniVM screenshot assets used in the README and related docs, including:

1. where screenshots are stored
2. naming conventions
3. the current screenshot inventory
4. the recommended maintenance workflow for future updates

---

## 1. Directory conventions

Screenshots are split into two groups:

### `docs/assets/`

Release-ready screenshots used directly in README files and documentation.

Characteristics:

- stable filenames
- intended for presentation
- should keep a consistent display order

### `docs/p/`

Raw screenshots kept for reference.

Characteristics:

- preserves source captures
- makes recropping / recompression / replacement easier later
- maps one-to-one to release-ready screenshots

---

## 2. Naming conventions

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

### 2.3 Naming guidance

- `omnivm`: project prefix
- `qt`: the screenshot comes from the Qt desktop app
- `<index>`: fixed two-digit display order used by the README
- `<scene>`: short stable English slug such as `overview` or `actions-menu`
- `raw`: marks the original source capture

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

## 4. Recommended maintenance workflow

When adding or replacing screenshots, the recommended process is:

1. put the raw capture into `docs/p/`
2. rename it using the standard pattern
3. crop / compress / export a presentation version into `docs/assets/` if needed
4. update:
   - `README.md`
   - `README.en.md`
   - `docs/screenshots.md`
   - `docs/screenshots.en.md`

---

## 5. Rules for future additions

### Replacing an existing scene

If you are only replacing one existing screenshot:

- keep the same index
- keep the same scene slug

This makes README references and historical organization more stable.

### Adding a new scene

If you are introducing a new screenshot category:

- use the next available index
- keep the scene slug short and stable

Example for a future settings page:

```text
docs/assets/omnivm-qt-06-settings.png
docs/p/omnivm-qt-06-settings-raw.png
```

---

## 6. Relationship to the README

The README should keep only the most useful screenshots for project-level preview.

This document is meant to maintain:

- the fuller screenshot inventory
- naming rules
- future update conventions

If the screenshot set grows further, prefer expanding this file while keeping the README focused on the most important visuals.
