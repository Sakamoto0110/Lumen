# Confirmed Lumen issues

**Document ID:** LUMEN-DOCS-ISSUES
**Lifecycle:** current
**Authority role:** evidence
**Indexing:** include

Each issue owns the diagnosis, reproduction and verification of one confirmed problem.

<!-- vaw-tracking:1 -->

<!-- vaw:block id="LUMEN-DOCS-I-001" -->
## Outdated receipt lookup

**Record ID:** LUMEN-DOCS-I-001

**Scope:** lumen

**Date:** 29/12/2026 01:28 -03:00

**Status:** fixed

**Severity:** medium

**Problem:** A contributor following the project instructions stopped before discovering the installed checker.

**Trigger:** Run the receipt lookup in the instructions at revision 6a7f63c.

**Evidence:** The previous location lacked the receipt. The existing state receipt identified both commands and the Lumen profile.

**Finding:** [Missing receipt](FINDINGS.md#project-setup-receipt-was-missing-from-the-documented-path)

**Report:** The old lookup failed before any adapter ran. Both existing adapters resolved when selected through the state receipt. This isolates the problem to the instructions.

**Resolution:** [Use the registered receipt](../AGENTS.md#check-the-vaw-installation) and [check both adapters](VALIDATIONS.md#project-documentation-check).
<!-- vaw:end -->
