# Lumen acceptance criteria

**Document ID:** LUMEN-DOCS-REQUIREMENTS
**Lifecycle:** current
**Authority role:** normative
**Indexing:** include

Define the outcome before running the check. Keep one stable identifier for each scenario and link every [attempt](VALIDATIONS.md) to it.

<!-- vaw-tracking:1 -->

<!-- vaw:block id="LUMEN-DOCS-REQ-001" -->
## Verify the project documentation

**Record ID:** LUMEN-DOCS-REQ-001

**Scope:** lumen

**Date:** 29/12/2026 01:28 -03:00

**Target:** The [project instructions](../AGENTS.md), the [project guide](../README.md) and the [tracking selection](../.governance/tracking/checkdocs.json).

**Scenario:** Resolve both adapters from the receipt. Compare the planning entries with the previous commit. Follow the guide links, check the eight registers and repeat the documentation pack preview.

**Expected:** Both adapters resolve Lumen and the guide reaches each register. All original work entries survive. A second preview preserves all nine documents.

**Expected failures:** Stop on a missing receipt, an incorrect profile, an unresolved link, a missing work entry or a new file proposed by the second preview.

**Acceptance:** Both adapter checks return working. The installed and source documentation checkers accept the selection. All thirty previous work entries retain their text and IDs. The preview proposes no additions.
<!-- vaw:end -->

<!-- vaw:block id="LUMEN-DOCS-REQ-002" -->
## Reproduce the public handoff

**Record ID:** LUMEN-DOCS-REQ-002

**Scope:** lumen

**Date:** 01/01/2027 05:59 -03:00

**Target:** A public revision, its Git LFS objects, the [independent checks](PROJECTS.md#independent-checks) and the [development package](HANDOFF.md#build-on-windows).

**Scenario:** Start from a public download with independent Git and LFS storage. Check the content and the power model without an SDK. On a Windows machine with the specified development tools, build from the downloaded sources, compare the Release declaration with [the baseline](../tests/runtime-assets.json) and verify an isolated export. Follow [one watch](../assets/crew_district/Bridge.md#replay-one-watch) in that package.

**Expected:** The public checks run without access to the author's workspace. The private build consumes the same declared files. The exported player opens the service desk, retains a single simulation through page changes and reflects the selected fan settings.

**Expected failures:** A missing model or unresolved LFS pointer must fail the content check. A reduced export must fail the baseline comparison. A partial package or a changed file must fail verification. If the private tools are unavailable, report that stage as untested.

**Acceptance:** Record the revision, LFS integrity, independent test results, SDK identity, declared inputs, package checks and observed fan response. Verify that the license and both dependency notices are included. A passing source check alone cannot establish player acceptance.
<!-- vaw:end -->
