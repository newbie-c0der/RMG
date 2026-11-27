# pa3q-S938BXXUDDZJB

No binary is stored in this directory. The feed serves the S938U1 DDZJB timer
payload to the `SM-S938B` rows:

```text
artifacts/pa3q-S938U1UEUDDZJB/cve-2026-98260-app.so
```

The payload embeds a kernel offset blob but does not check the running release
against it, and `S938BXXUDDZJB` is the same model, kernel version and firmware
branch as `S938U1UEUDDZJB`. The S928B port established that regional builds of
one firmware keep the same structure layouts and symbol offsets, so a second
4.5 MB copy is not published before the B kernel has been measured.

If the chain faults on an SM-S938B, the B offsets differ: recover `vmlinux`
from that device's `boot.img`, derive a profile, and publish a real
`cve-2026-98260-app.so` here. See `docs/SM-S938B-S938BXXUDDZJB.md`.
