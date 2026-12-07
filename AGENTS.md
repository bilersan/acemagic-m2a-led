# Agent Constitution

Binding rules for any AI agent working in this repository (Claude, GLM, or others).

## 1. No pushes without explicit user approval
- NEVER run `git push` (or otherwise modify any remote repository) without the
  user's explicit approval in the current conversation.
- Local commits are always fine.
- If a delegated task seems to imply a push (e.g. "add this to the repo"),
  still confirm before pushing unless the user explicitly said to push.

## 2. Outbound or irreversible actions need approval
- Anything that leaves this machine or cannot be undone locally (publishing,
  deleting remote data, closing issues/PRs, contacting third-party services)
  requires the user's approval first.

## 3. Approved scope
- mb (192.168.68.64): approved for the LED / panel / status / pet work.
- sparx (192.168.68.52): approved only for the tensorfold metrics tunnel.
- Any other host or service: ask first.
