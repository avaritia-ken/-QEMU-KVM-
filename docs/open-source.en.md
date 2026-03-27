# Open Source Publishing Guide

> Language: [中文](./open-source.md) | **English**

This document explains how to prepare the project for publishing to GitHub as a clean public repository.

---

## 1. Recommended approach

Use:

```bash
./scripts/prepare-open-source.sh
```

It generates a **clean public snapshot** under:

```text
.publish/open-source/<project>-public-<timestamp>/
```

This is useful for:

- publishing to GitHub
- creating a new public repository
- avoiding accidental upload of runtime data, build artifacts, and large local images

---

## 2. What it excludes

By default, it excludes content that is usually not suitable for direct public upload:

- `.andvm/`
- `.build/`
- `.cache/`
- `.publish/`
- `.idea/` / `.vscode/`
- raw screenshots under `docs/p/`
- large media / archives under `iso/`
- `apps/desktop/node_modules`
- `apps/desktop/dist`
- `apps/desktop/src-tauri/target`

This usually leaves:

- script source code
- the Qt project
- documentation
- presentation-ready screenshots under `docs/assets/`
- config templates

---

## 3. Common usage

### 3.1 Generate a clean public snapshot

```bash
./scripts/prepare-open-source.sh
```

### 3.2 Set the exported public project name

```bash
./scripts/prepare-open-source.sh --name OmniVM
```

### 3.3 Initialize git in the exported directory

```bash
./scripts/prepare-open-source.sh --init-git
```

### 3.4 Initialize git and add your GitHub remote

```bash
./scripts/prepare-open-source.sh \
  --init-git \
  --remote git@github.com:yourname/OmniVM.git
```

### 3.5 Initialize git and try to create an initial commit

```bash
./scripts/prepare-open-source.sh --init-git --commit
```

> If your machine does not have `git user.name` / `git user.email` configured, the script will skip the automatic commit and warn you.

---

## 4. Extra file added to the export

The script also creates:

```text
OPEN_SOURCE_CHECKLIST.md
```

This reminds you to check:

- the LICENSE
- the README title
- `.gitignore`
- screenshots
- the remote URL

---

## 5. Recommended GitHub flow

If the script generated:

```text
.publish/open-source/OmniVM-public-20260327-100000/
```

then the usual next steps are:

```bash
cd .publish/open-source/OmniVM-public-20260327-100000
git remote add origin <your-github-url>
git push -u origin main
```

---

## 6. What to review before publishing

### Must review

- `README.md`
- `README.en.md`
- `docs/assets/`
- `.gitignore`

### Strongly recommended

- add a `LICENSE`
- confirm the project title, repository name, and screenshot naming are consistent
- confirm no runtime data or large private binaries were included

---

## 7. Relationship to the current working directory

`prepare-open-source.sh` does **not** directly convert your current working directory into the public repository.

Instead, it:

- uses the current repo as the source
- creates a separate public-ready copy
- optionally initializes git inside that exported directory

This is safer and better for repeated attempts.

---

## 8. Related files

- Main README: [`../README.md`](../README.md)
- English README: [`../README.en.md`](../README.en.md)
- Screenshot guide: [`./screenshots.en.md`](./screenshots.en.md)
- Cleanup guide: [`./cleanup.en.md`](./cleanup.en.md)
- Publishing script: [`../scripts/prepare-open-source.sh`](../scripts/prepare-open-source.sh)

## 9. Final pre-publish check

Recommended:

```bash
./scripts/check-open-source.sh
```

If you want to validate an exported public snapshot, you can also run:

```bash
./scripts/check-open-source.sh --path .publish/open-source/<export-dir>
```

It helps catch:

- missing `LICENSE`
- README titles not unified to `OmniVM`
- missing screenshot assets
- incomplete `.gitignore` rules
- leftover runtime directories or large local media

