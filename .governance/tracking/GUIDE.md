# Lumen documentation tracking

The [roadmap](../../ROADMAP.md) owns deliveries and their acceptance criteria.
The [TODO list](TODO.md) owns the work for those deliveries. Design decisions
and their rationale live in the [design documents](<../../gdd/WorldDocs/Titan Class Design.md>).

Keep the roadmap overview and its Mermaid diagram above the tracking marker.
Draw arrows for real prerequisites and use the table to summarize the tracked
status. Keep the level-two work ID headings stable and write phase titles,
acceptance criteria, observed results, and remaining checks underneath each
entry. Update the overview row whenever a phase changes. Assign target versions
when decided and date recorded events.

When closing a phase, check its own acceptance criteria after its children
are complete. Link the observed result and record the environment and coverage
limits. A completed group reports once to its parent.

Use the PowerShell 7 documentation check in [AGENTS.md](../../AGENTS.md).
The [tracking configuration](checkdocs.json) explicitly selects Lumen's
planning documents.

## Investigate one observation

Link a [finding](../../docs/FINDINGS.md) to the affected phase and identify
the environment where it was observed. Move the diagnosis to a single
[issue](../../docs/ISSUES.md) when there is enough evidence to reproduce it.
Keep the finding and link both ways.

Write [acceptance criteria](../../docs/VALIDATION_REQUIREMENTS.md) before
the first attempt. Append [results](../../docs/VALIDATIONS.md) with the
revision, expected failure and observed outcome. Preserve earlier attempts.
For an accepted roadmap change, write the [decision](../../docs/HISTORY.md)
and [reader summary](../../docs/CHANGELOG.md) with one change ID and date.

Retain all existing planning IDs. Wrap new records in matching VAW block
markers. The [selection](checkdocs.json) includes eight registers. The
[project guide](../../README.md) is the ninth document. Local search reviews
cover the selected commit only. Pending edits require a fresh review after
they are committed.
