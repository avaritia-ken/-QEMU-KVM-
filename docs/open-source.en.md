# Open Source Publishing Guide

> Language: **English**

Scope: export steps and pre-push checks.

---

## 1. Export command

```bash
./scripts/prepare-open-source.sh
```

Default output directory:

```text
.publish/open-source/<project>-public-<timestamp>/
```

Use:

- publishing to GitHub
- creating a separate public repository
- leaving runtime data, build output, and large local media out of the upload

---

## 2. Default exclusions

The export skips:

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

Usually keeps:

- script source code
- the Qt project
- documentation
- presentation screenshots under `docs/assets/`
- config templates

---

## 3. Common commands

### Generate a public snapshot

```bash
./scripts/prepare-open-source.sh
```

### Set the exported project name

```bash
./scripts/prepare-open-source.sh --name OmniVM
```

### Initialize git in the exported directory

```bash
./scripts/prepare-open-source.sh --init-git
```

### Initialize git and add a GitHub remote

```bash
./scripts/prepare-open-source.sh \
  --init-git \
  --remote git@github.com:yourname/OmniVM.git
```

### Initialize git and try to create the first commit

```bash
./scripts/prepare-open-source.sh --init-git --commit
```

If `git user.name` / `git user.email` is missing, the script skips the automatic commit.

---

## 4. Extra file in the export

Also creates:

```text
OPEN_SOURCE_CHECKLIST.md
```

Checklist items:

- `LICENSE`
- README title
- `.gitignore`
- screenshots
- remote URL

---

## 5. Typical GitHub flow

Example export dir:

```text
.publish/open-source/OmniVM-public-20260327-100000/
```

Next steps:

```bash
cd .publish/open-source/OmniVM-public-20260327-100000
git remote add origin <your-github-url>
git push -u origin main
```

---

## 6. What to review before publishing

Check:

- `README.md`
- `README.en.md`
- `docs/assets/`
- `.gitignore`

Also check:

- a `LICENSE` exists
- repository name, project title, and screenshot naming are consistent
- runtime data and large private binaries were not included

---

## 7. Working-directory behavior

`prepare-open-source.sh` does not convert the current working directory into the public repo.

Behavior:

- uses the current repo as the source
- creates a separate public copy
- optionally initializes git in that exported directory

That makes repeated export attempts easier and safer.

---

## 8. Related files

- Main README: [`../README.md`](../README.md)
- English README: [`../README.en.md`](../README.en.md)
- Screenshot guide: [`./screenshots.en.md`](./screenshots.en.md)
- Cleanup guide: [`./cleanup.en.md`](./cleanup.en.md)
- Publishing script: [`../scripts/prepare-open-source.sh`](../scripts/prepare-open-source.sh)

---

## 9. Final check

```bash
./scripts/check-open-source.sh
```

Check a snapshot directly:

```bash
./scripts/check-open-source.sh --path .publish/open-source/<export-dir>
```

Checks:

- missing `LICENSE`
- README titles not unified to `OmniVM`
- missing screenshot assets
- incomplete `.gitignore` rules
- leftover runtime directories or large local media
