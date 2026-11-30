# BakaSU + SUSFS experimental build

`.github/workflows/bakasu-susfs.yml` builds an artifact-only BakaSU/SUSFS pair for one KMI. It does not
publish to a feed and does not replace the normal BakaSU daemon.

The workflow pins BakaSU to `99ff0a27ca5477180da6d70e7387b91b0a9aa5b7`, applies the Samsung KDP/RKP/
DEFEX patch, and merges SUSFS `2.3.0-gki` at `ba5c6d00977719f43cc827d362374a192c0e5c1a`. The SUSFS
sources and daemon are fused into the BakaSU module/`ksud` pair; the module is not loaded as a second
companion LKM.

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

These are build artifacts, not a device-ready feed release. First confirm both jobs compile and the
module contains the SUSFS entry points. Device validation must then confirm BakaSU root and the existing
SELinux-hide toggle cycle still work before enabling SUSFS options. Test AVC log spoofing separately
and verify the SUSFS command succeeds and the intended AVC entries change. Keep the ordinary BakaSU
payload available for recovery; this experimental build is not yet device-confirmed.
