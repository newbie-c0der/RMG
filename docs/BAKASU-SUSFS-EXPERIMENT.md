# BakaSU + SUSFS experimental build

`.github/workflows/bakasu-susfs.yml` builds a BakaSU/SUSFS pair for one KMI. The normal BakaSU daemon
remains unchanged; the SUSFS daemon is listed separately in `support/kernelsu-generic-susfs.json`.

The workflow pins BakaSU to `99ff0a27ca5477180da6d70e7387b91b0a9aa5b7`, applies the Samsung KDP/RKP/
DEFEX patch, and merges SUSFS 2.4.0 at `a08a2fec0e9db055ccc1d7a713c5fc28c0d89070`. The SUSFS
sources and daemon are fused into the BakaSU module/`ksud` pair; the module is not loaded as a second
companion LKM.

The standalone SUSFS LKM source implements Priority UID in this pin but does not yet implement
`CMD_SUSFS_SET_SUS_PATH_UID_FILTER` (`0x55554`). The workflow therefore adds an ABI-compatible LKM
overlay for that command: it resolves the selected package UIDs from `packages.list`, publishes the
allow-list with RCU, and integrates it into the existing SUS_PATH visibility gate. Selected apps can
see registered paths; other app UIDs remain subject to SUS_PATH hiding. This overlay is experimental
and currently refreshes package UIDs when the manager sends the command; after app reinstall/update,
reapply the filter before testing. It must pass CI plus on-device visibility and UID tests before the
artifact is considered usable.

**Do not set BakaSU's `CONFIG_KSU_SUSFS` for this variant.** In BakaSU that symbol selects an alternate
hook backend and its kernel-tree SUSFS ABI. This experiment instead keeps BakaSU's tested tracepoint
backend and Samsung hooks, then initializes the separately merged SUSFS sources. That lets BakaSU's
existing `ksud` SUSFS configuration, including AVC log spoofing, send commands to the merged SUSFS
implementation.

## Run and test

Run **Actions → BakaSU + SUSFS (experimental) → Run workflow**. Start with `android15-6.6`, the target
KMI for the SM-S938B. The workflow produces two artifacts:

- `bakasu-susfs-android15-6.6` — the merged `kernelsu.ko`
- `ksud-bakasu-susfs-android15-6.6` — the daemon with that module embedded

The earlier 2.3.0 build passed CI; this 2.4.0 pin and the new overlay have **not** yet passed a build.
Do not install or publish it until CI succeeds. Afterward, first verify BakaSU root and the existing
SELinux-hide toggle cycle, then test SUS_PATH visibility and Priority UID separately before combining
them. Test AVC log spoofing separately and verify the command succeeds and the intended AVC entries
change. Keep the ordinary BakaSU payload available for recovery.
