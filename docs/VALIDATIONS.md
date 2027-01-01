# Lumen validation runs

**Document ID:** LUMEN-DOCS-VALIDATIONS
**Lifecycle:** current
**Authority role:** evidence
**Indexing:** include

Record the environment for every attempt against the [original criteria](VALIDATION_REQUIREMENTS.md). Distinguish reference-viewer results from acceptance in PixieEngine.

<!-- vaw-tracking:1 -->

<!-- vaw:block id="LUMEN-DOCS-RUN-001" -->
## Project documentation check

**Record ID:** LUMEN-DOCS-RUN-001

**Scope:** lumen

**Date:** 29/12/2026 01:32 -03:00

**Requirement:** [Verify the project documentation](VALIDATION_REQUIREMENTS.md#verify-the-project-documentation)

**Environment:** Windows, PowerShell 7, the VAW source checker and the installed Codex and Claude adapters.

**Revision:** 6a7f63c with the documentation updates under review.

**Tree state:** dirty

**Seed:** none

**Replay:** Follow the [project instructions](../AGENTS.md#check-the-vaw-installation) for each adapter. Check the [tracking selection](../.governance/tracking/checkdocs.json) with both installed and source checkers. Compare the thirty earlier work entries with the previous revision. Preview the project pack with history and the existing task list path.

**Expected:** Both adapters resolve Lumen and the guide reaches each register. All original work entries survive. A second preview preserves all nine documents.

**Actual:** Both adapters resolved the registered project. Each register was reachable and all earlier planning entries retained their original text.

**Evidence:** All three checkers accepted the selection. Both installed commands returned working. The preview preserved nine documents and proposed no additions. The original roadmap and task entries matched their prior bytes.

**Result:** passed

**Gaps:** none
<!-- vaw:end -->

<!-- vaw:block id="LUMEN-DOCS-RUN-002" -->
## Export after automatic SDK discovery

**Record ID:** LUMEN-DOCS-RUN-002

**Scope:** lumen

**Date:** 01/01/2027 06:04 -03:00

**Requirement:** [Reproduce the public handoff](VALIDATION_REQUIREMENTS.md#reproduce-the-public-handoff)

**Environment:** Windows x64, Git LFS, MSVC, Ninja and the local-development Pixie SDK 0.8.0.0. The SDK override was unset.

**Revision:** 21a465b. The Release cache was created at 16d3fe5 with the same preset, CMake project and game sources.

**Tree state:** clean

**Seed:** none

**Replay:** In a public clone, use the default SDK lookup, configure Release and run the [development export](HANDOFF.md#build-on-windows) with a new output directory.

**Expected:** The public checks run without access to the author's workspace. The private build consumes the same declared files. The exported player opens the service desk, retains a single simulation through page changes and reflects the selected fan settings.

**Actual:** The independent checks passed and the Release executable linked. Export stopped before writing a bundle. The exporter reported that the output was inside the project or SDK.

**Evidence:** The cache contained an empty override. The export helper had resolved that empty string to the checkout directory, so any output under `build/` appeared to be inside the SDK. The correct SDK was installed and had already compiled the game.

**Result:** failed

**Gaps:** The package and its walkthrough remained untested in this attempt. Check both implicit and explicit selections on the next run.
<!-- vaw:end -->
