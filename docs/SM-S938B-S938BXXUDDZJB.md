# SM-S938B / S938BXXUDDZJB porting record

Support for the international Galaxy S25 Ultra on build `S938BXXUDDZJB`,
derived from the device-tested `SM-S938U1` / `S938U1UEUDDZJB` profile.

**Status: feed entry added, hardware validation pending.** The exploit and the
KernelSU daemons are the S938U1 DDZJB pair, served to the B model as test
artifacts. Nothing in this record claims the chain has run on an SM-S938B.

## Device

| Field | Value |
| --- | --- |
| Package model | `SM-S938B` |
| AP/PDA package | `S938BXXUDDZJB` |
| Device codename | `pa3q` |
| Kernel release | `6.6.127-android15-8-p87b1ce1-abogkiS938BXXUDDZJB-4k` |
| Kernel version | `6.6.127` |
| Kernel KMI | `android15-6.6` |

## Why the S938U1 payload is shared

The repository's DDZJB exploit,
`artifacts/pa3q-S938U1UEUDDZJB/cve-2026-98260-app.so`, carries a kernel offset
blob (page offset, timer/cred/SELinux/user-ns links, task and cred layouts) but
does **not** compare the running release against the string in that blob. The
release string is metadata; the addresses are what the chain uses.

`S938BXXUDDZJB` and `S938U1UEUDDZJB` are the same hardware (`pa3q`), the same
kernel version and the same firmware branch, differing only in the regional
build label that the kernel stamps into `linux_banner`/`init_uts_ns`. That is
the same situation the S928B port documented: `S928BXXS6DZF2` and
`S928USQS6DZF2` had byte-identical structure layouts and symbol offsets for the
same firmware, with only a `"nfnetlink_log"` string offset differing.

So the entry reuses the U1 artifact rather than storing a second 4.5 MB copy of
a binary that is expected to be identical. If the timer chain faults on the B
kernel, the offsets differ and this device needs its own port derived from the
B `boot.img` (see [Exact pair](#exact-pair-and-a-real-b-port)).

## KernelSU daemons

The three entries initially point at the S938U1 DDZJB pairs. That is not the
exact-release pairing a device entry normally gets, and the display names say
`(test daemon)` for it. It is expected to load because of how late-load works:

- `ksud`'s `late_load` calls `ksuinit::load_module`, which reads the kernel's
  own "required vermagic" message, rewrites the module's `vermagic=` line and
  retries `init_module` once. The DDZJB module names
  `...abogkiS938USQUDDZJB-4k`; the B kernel asks for
  `...abogkiS938BXXUDDZJB-4k`, and the loader supplies it.
- The modules this repository publishes carry an empty `__versions` section (the
  S928B record audits this), and the Samsung patch resolves KDP/RKP symbols at
  run time rather than at build time, so a sibling release on the same kernel
  branch has the same imports.

The generic tier already relies on the same rewrite; the difference here is
that the module was built for one release instead of the DDK's.

## Support

Feed rows in `support/targets-v3.json`:

| Payload | Flavour | Daemon |
| --- | --- | --- |
| `pa3q-S938BXXUDDZJB-cve-2026-98260-ksu` | `kernelsu` | `ksud-pa3q-S938U1UEUDDZJB-kdp` |
| `pa3q-S938BXXUDDZJB-cve-2026-98260-ksun` | `kernelsu-next` | `ksud-next-pa3q-S938U1UEUDDZJB-kdp` |
| `pa3q-S938BXXUDDZJB-cve-2026-98260-rsksu` | `resukisu` | `ksud-rsksu-pa3q-S938U1UEUDDZJB-kdp` |

All three declare `SM-S938B` and the exact release
`6.6.127-android15-8-p87b1ce1-abogkiS938BXXUDDZJB-4k`. The exact string is
deliberate: the app also accepts a three-part `6.6.127`, and a row written that
way would match every other S938 build on the same kernel instead of tying the
entry to this firmware.

## Hardware validation

Pending. What a successful run looks like, in the order the app reports it:

1. The timer payload reaches the `uhexec` handoff and the app prints its
   success markers.
2. `kernelsu.ko loaded successfully!` and the module appears in
   `/proc/modules` without a reboot.
3. The manager reports the exact B kernel release and one working superuser.

A kernel panic or watchdog reset before step 2 means the U1 offset blob does
not describe this kernel; do not repeat the attempt in the same boot.

## Exact pair and a real B port

Once the shared daemon is confirmed on hardware, the exact-release pair can be
built with `ksu-build.yml` (manual dispatch):

```text
flavor:          kernelsu        # repeat for kernelsu-next and resukisu
ksu_ref:         v3.3.0          # the ref the shared pair was built from
target_id:       pa3q-S938BXXUDDZJB
target_release:  6.6.127-android15-8-p87b1ce1-abogkiS938BXXUDDZJB-4k
pair_kmi:        android15-6.6
migrate:         pa3q-S938BXXUDDZJB-cve-2026-98260-ksu
publish:         true
```

The `migrate` input is the one thing this first publish needs beyond a normal
one: the row still names the U1 daemon, so the job has to be told which entry
is moving onto the new pair (`--migrate --payload-id`, see
`tools/update_feed.py`). After that the row names
`ksud-pa3q-S938BXXUDDZJB-kdp`, and a later release is republished in place
without it. Repeat the dispatch once per flavour, with that flavour's own
payload id.

A B-specific exploit is a separate job: decompress the B `boot.img`, recover
`vmlinux`, re-derive the offsets in `src/targets/pa3q-S938U1UEUDDZJB/profile.h`,
and rebuild `artifacts/pa3q-S938BXXUDDZJB/cve-2026-98260-app.so` with the
repository's `Makefile`. Nothing in this repository can do that without the
device's kernel image.

## Not included

FinaSU (`LyraVoid/FinaSU`) is **not** a flavour here. Two things block it:

- The app recognises exactly `kernelsu`, `kernelsu-next` and `resukisu`; a
  `"flavor": "finasu"` row is refused rather than read as the default.
- FinaSU has no Samsung KDP/RKP/DEFEX port, so its credential path hits the
  same refcount panic the Samsung patch exists to prevent. Porting the patch
  onto FinaSU's reorganised tree is a separate change.

FinaSU's kernel does trust the official KernelSU manager signature by default
(the first row in `kernel/manager/apk_sign.c` is the upstream certificate), so
a FinaSU kernel can be driven by the app's existing manager once it is patched
for Samsung - but that is the work above, not a feed edit.
