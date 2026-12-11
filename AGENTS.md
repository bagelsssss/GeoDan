# Agent Workflow & Buglogging Protocol

All AI agents (Gemini, Claude, and any future collaborators) working on `bagelsssss/GeoDan` **must** follow this protocol on every session.

## 1. Mandatory Pre-Task Read (`BUGLOG.md`)
- Before writing code, modifying physics/analyzers, creating branches, or merging PRs, **read `BUGLOG.md` at the repository root** (`BUGLOG.md`).
- Do not re-introduce regressions for issues already marked **Fixed** in `BUGLOG.md`, and do not re-investigate items marked **Retracted**.

## 2. Mandatory Commit Logging (Pushed & Yet-to-Be-Pushed)
Every agent **must** update the **Commit & Pending-Work Log** inside `BUGLOG.md` for **every** commit:
1. **Pushed Commits:** Whenever you push a commit to any branch on GitHub, record its short SHA, branch name, author/agent, linked `BUG-XXX` IDs, and summary in `BUGLOG.md`.
2. **Yet-to-Be-Pushed Commits (Local / Sandbox / Pending Patches):** If you create commits locally or in a sandbox without GitHub push credentials (or leave staged/unpushed commits at the end of a session), you **must** log them in the **Yet to Be Pushed** table in `BUGLOG.md` (or provide the exact `BUGLOG.md` entry in your handoff block) including:
   - Local commit SHA / patch identifier and base commit SHA
   - Target branch name
   - List of modified files and linked `BUG-XXX` IDs
   - Current status (`PENDING PUSH`)

## 3. Branch & Master Requirements
- `BUGLOG.md` and `AGENTS.md` must exist at the root of:
  - `main`
  - Every agent's master branch (`gemini-workflow/master`, `claude-workflow/master`, etc.)
  - Every active implementation/feature branch (`<agent>-implementation/<topic>`)
- When cutting a new branch, always branch from an up-to-date master that contains `BUGLOG.md`.
- Before merging any `<agent>-implementation/<topic>` branch into `<agent>-workflow/master` or opening a PR into `main`, ensure `BUGLOG.md` reflects every bug fixed, newly discovered, or still open in that branch.

## 4. Repository Guardrails
- **Owner-controlled files:** Do not edit `README.md` without explicit permission from the repository owner (`bagelsssss`).
- **Algorithm cache invalidation:** Bump `kAlgorithmVersion` in `src/core/GeoDanEngine.hpp` whenever physics, parsing, or scoring behavior changes so stale cached ratings are not reused.
