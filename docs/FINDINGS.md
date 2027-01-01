# Lumen findings

**Document ID:** LUMEN-DOCS-FINDINGS
**Lifecycle:** current
**Authority role:** evidence
**Indexing:** include

Record one observation at a time. Identify the affected revision, the environment and the smallest comparison that could explain the difference.

<!-- vaw-tracking:1 -->

<!-- vaw:block id="LUMEN-DOCS-F-001" -->
## Project setup receipt was missing from the documented path

**Record ID:** LUMEN-DOCS-F-001

**Scope:** lumen

**Date:** 29/12/2026 01:28 -03:00

**Status:** promoted

**Observation:** The path in the project instructions did not contain a setup receipt, although both adapter directories existed.

**Evidence:** The previous instructions selected the disposable directory. The installation registry and both command paths identified the state directory.

**Investigation:** Compared both locations in the same checkout and read the registered project ID before using its commands.

**Outcome:** confirmed-defect

**Disposition:** Keep the installation intact and correct the lookup in the instructions.

**Issue:** [Outdated receipt lookup](ISSUES.md#outdated-receipt-lookup)
<!-- vaw:end -->
