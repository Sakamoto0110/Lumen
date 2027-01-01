# Lumen project instructions

Lumen is a PixieEngine game. Confirm the Git checkout and project root before
editing, especially when resuming a chat opened in another folder. Start at
the [developer handoff](docs/HANDOFF.md).

## Public checkout

Use the [standalone checks](docs/PROJECTS.md#independent-checks) without
VAW or a private SDK. Review changed links and run the tests relevant to
your changes. State which player checks still require access. Keep the
authoring and documentation rules below. Do not copy private setup files.

## Check the VAW installation

This section and the installed documentation checker apply to the owner's
managed workspace. When VAW is installed, use the registered `lumen`
checkout or one of its Git-linked worktrees.

Use PowerShell 7 from the active checkout. Set `$adapter` to `codex` in Codex or
`claude` in Claude.

```powershell
$checkout = git rev-parse --show-toplevel
$commonGitDir = git rev-parse --path-format=absolute --git-common-dir
$project = Split-Path -Parent $commonGitDir
$adapter = 'codex'
$receipt = Join-Path $project '.governance/state/project-setup.json'
$setup = Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json
$vaw = $setup.adapters.$adapter.commandPath
& $vaw check -RepositoryPath $project
& $vaw skills list -Agent $adapter -RepositoryPath $project -Json
```

Expect a `working` installation and the local `lumen` binding. Read the
installed `project-binding` skill for route checks and the catalog entries
relevant to the task. Use the active checkout for project edits.

## Work on design and documentation

- Start with the [project index](README.md) and the linked design documents.
- Keep world and ship design in `gdd/WorldDocs/`, with the schematics in
  `gdd/Autoria/Intermediates/blueprints/`. Keep asset specifications beside their source assets.
- Carry existing owner decisions forward. Record proposed changes as proposals
  and note when the current drawings differ from the approved text.
- Keep project instructions and new documentation in English.

Use the [tracking guide](.governance/tracking/GUIDE.md) when updating the
[roadmap](ROADMAP.md). In a managed workspace, run the installed VAW documentation checker from
PowerShell 7 after changing project documentation. Reuse `$vaw` and `$checkout`
from the commands above.

```powershell
$checkDocs = Join-Path (Split-Path -Parent $vaw) 'scripts/checkdocs.ps1'
$tracking = Join-Path $checkout '.governance/tracking/checkdocs.json'
& $checkDocs -RepositoryPath $checkout -ConfigPath $tracking -IncludeUntracked
```

Keep `.governance/state/`, private databases, local reviews, recovery files and
`worktrees/` shortcuts out of Git. Use the registered checkout path for worktree operations.
