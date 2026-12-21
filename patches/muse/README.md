# muse submodule overlay patches

These patches are applied to the **working tree** of the `muse` submodule AFTER
`git submodule update --init --recursive`. They are NOT committed inside the
submodule — the muse gitlink stays pinned at the pristine upstream SHA, so the
fork never diverges from upstream muse at the pointer level. The overlay is
re-applied automatically by `+Update (from upstream)+.bat`.

## 0001-commandstate-enabled-actions-support.patch

**What:** two edits in `muse/framework/ui/`:
- `framework/ui/internal/uiactionsregister.cpp:190` — `state.enabled` -> `state.enabled()`.
- `framework/ui/uimodule.cpp` — add `#include "internal/uiactionsregister.h"`
  (guarded by `#ifdef MUSE_MODULE_ACTIONS_SUPPORT`, alongside the other
  `internal/*` includes).

**Why:** upstream muse commit `f95f50eba` ("changed CommandState bool enabled to
Ret ret") converted `muse::rcommand::CommandState::enabled` from a data member to
a method `bool enabled() const`. It fixed the 6 call sites it knew about but
missed `uiactionsregister.cpp:190`, and `uimodule.cpp` was already missing the
`uiactionsregister.h` include. Both defects are latent upstream because
`MUSE_MODULE_ACTIONS_SUPPORT` defaults **OFF** in muse
(`framework/cmake/MuseDeclareOptions.cmake`), so upstream muse CI never compiles
that code. **Reprise/MuseScore forces `MUSE_MODULE_ACTIONS_SUPPORT=1`**, so the
app build DOES compile it and hits both errors (C3867, C2065/C2027/C2039).

**Invariant:** the muse submodule gitlink must remain pristine at the pinned
upstream SHA. Never `git -C muse commit` these edits. They live only in the
working tree, re-applied by the update batch.

**When upstream fixes it:** if `git apply` of this patch ever FAILS (the update
batch prints a warning and continues), upstream has very likely fixed the call
site / include. At that point: delete this patch file and remove the
"Re-apply muse overlay patches" step from `+Update (from upstream)+.bat`.
