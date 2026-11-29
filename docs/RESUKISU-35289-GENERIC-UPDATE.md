# BakaSU 35289 generic-daemon update

## Goal

Replace the published ReSukiSU generic daemon (`35171`, UAPI `4`) with a
BakaSU build that matches manager `v4.2.0-rc3` (`35289`, UAPI `6`). The source
is BakaSU commit
`99ff0a27ca5477180da6d70e7387b91b0a9aa5b7`; its full history contains 4589
commits, so the ReSukiSU version arithmetic gives `30700 + 4589 = 35289`.
The source declares UAPI `6`.

## Samsung patch

`kernelsu/patches/ReSukiSU-99ff0a27ca5477180da6d70e7387b91b0a9aa5b7-samsung-kdp-rkp-defex.patch`
rebases the existing rc3 Samsung KDP/RKP/DEFEX support onto that source
revision. BakaSU has since reorganized SELinux hiding into
`kernel/feature/selinux_hide/selinux_hide.c` and
`selinux_hide_auto.c`; the RKP fallback for its protected hooks is carried
into the latter file.

The patch applies cleanly to the named commit, and the generic build completed
after the version checker was taught to accept BakaSU's renamed Kbuild output.
On-device testing found two SELinux-hide issues. The Samsung kprobe fallback's
recursion guard used `xa_store(..., GFP_KERNEL)` from a kprobe pre-handler, which
runs in atomic context and cannot sleep; it now uses `GFP_ATOMIC`. A later
toggle-cycle report showed all routes registering again, but the DirtySepolicy
context/access handlers were not being observed after re-enable. The automatic
routes now remain installed while the feature is disabled and are gated by the
enabled flag, avoiding probe unregister/re-register on each toggle. Temporary,
rate-limited diagnostics report only DirtySepolicy-related queries. This change
needs a fresh CI publish and on-device validation.

## Build and publish

After committing and pushing this change, run **Actions → KernelSU → Run
workflow** with:

```text
flavor:         resukisu
ksu_ref:        99ff0a27ca5477180da6d70e7387b91b0a9aa5b7
daemon_version: 4.2.0-rc3
generic_kmis:   ["android12-5.10","android13-5.15","android14-6.1","android15-6.6"]
publish:        true
```

The full commit is the source ref that produces driver code `35289`; the
separate `daemon_version` keeps the generic feed's manager-facing release name
at `4.2.0-rc3` instead of incorrectly publishing the commit hash as a version.
The workflow builds all four generic KMIs, verifies the driver version, and
publishes the artifact's real size and SHA-256 into
`support/kernelsu-generic.json`.

The CI publish step pushes a commit to the configured repository's current
branch. Review that feed commit before installing the update on the phone. Once
installed, check kernel logs for `selinux_hide: diag context`, `diag access`,
`diag setprocattr`, and `diag status_open` around the first enable and a
disable/re-enable cycle.
