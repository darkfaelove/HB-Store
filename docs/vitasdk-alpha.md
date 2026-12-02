# VitaSDK alpha 0.2.0

## What changed

The original Sony-SDK/PAF UI is not portable by changing a toolchain file.
The default build replaces it with a small native vita2d/PGF browser. It keeps
the official VitaDB and CBPS endpoints and uses the separate title `HBST00001`.

The old downloader uses SceDownload in SceShell. tls_fixer intentionally
excludes SceShell from its modern HTTP provider because shared Sony code
cannot import its private replacement. Removing that exclusion is not a safe
fix. This port instead injects a **new private user module** into SceShell
after an explicit in-app warning and confirmation.

The helper statically links curl/Mbed TLS and owns an 8 MiB newlib heap.
Its runtime is initialized on its newly created thread, never on Shell's
loader thread (newlib reentrancy initialization changes thread-local state).
Neither binary imports SceHttp, SceSsl or PAF. The helper wraps fatal newlib
process-exit paths so a runtime fatal error stops its thread rather than
deliberately calling `sceKernelExitProcess` on SceShell. These design measures
are **not proof of safe behavior on hardware**.

**Not yet ported:** automatic VPK installation/promotion, native download
notifications, screenshots/icons in lists, search, custom sources, original
settings and translated PAF resources. The new browser is English-only.
Original LiveArea artwork remains.

## TLS

VitaSDK curl-mbedtls and tls_fixer use the same PEM CA bundle path:
`vs0:data/external/cert/CA_LIST.cer`. HB Store reads that bundle, verifies
certificates and hostnames, and permits only HTTPS, including redirects.
There is no insecure TLS mode and no HTTP fallback.

tls_fixer Full is a way to update certificates; its runtime hooks are not a
dependency of this port. Follow its installer instructions and compatibility
warnings. HB Store does not install it or change the certificate store.
Ensure the Vita's date/time is correct. A stale/missing certificate bundle
causes a visible error rather than a reported successful download.

## Queue and saved files

- The app publishes fixed-size, versioned job records under
  `ux0:data/HBStore/queue`. URLs are bounded, HTTPS-only and kept out of filenames.
- IDs contain exactly 16 lowercase hex digits. Truncated/invalid records are
  rejected. The helper alone claims jobs by renaming `.ready` to `.running`.
- A heartbeat containing monotonic and wall-clock time indicates a recently
  active helper; a successful module-load return is not treated as readiness.
- Progress/status is written to disk. Cancellation is cooperative and may
  wait for curl's next progress callback. Connect timeout is 15 seconds,
  low-speed timeout 45 seconds; catalog requests have a 60-second limit.
- Transfers write `.part`, then finalize only after curl reports success.
  Failure/cancellation removes partial data. VPKs must begin with a ZIP local
  header. This is **not** full archive, signature or authenticity verification.
- Files are stored as `<jobid>.vpk` or `<jobid>.data` under
  `ux0:data/HBStore/downloads`. Install/extract manually in VitaShell.
- Jobs interrupted while running are retried **from the beginning** when
  the helper is enabled again; HTTP range-resume is not implemented.
  Failed or cancelled completed jobs are not retried automatically.
- The helper is not installed in taiHEN boot configuration and is disabled
  by reboot. There is no guarantee of downloading while suspended or with
  Wi-Fi powered down. This does not integrate Sony's native download queue.
- The queue is disk-backed, not transactional or power-loss safe. Vita's
  newlib replacement rename removes an existing destination first, and no
  fsync/journal is implemented. Cache/status reads can briefly fail during
  replacement. Keep backups and do not treat this alpha as an installer.
- Do not remove/update HB Store while its helper is active; reboot first.
  Avoid editing queue files while the helper is active.

## Tested toolchain

Built on Linux x86_64 using the public VitaSDK snapshot:

`https://github.com/vitasdk/autobuilds/releases/tag/sdk-snapshot-20261128.981.1`

Archive: `vitasdk-x86_64-linux-gnu-2026-11-28_14-17-52.tar.bz2`

SHA-256:
`49fa94986034df0290e522d8392f0e0144640ed353545a63913cfbcc7fbe0a21`

- GCC 15.2.0, hard-float; vdpm nightly sequence `20261128112`.
- curl-mbedtls 8.23.0-1; Mbed TLS 3.6.5-1.
- taihen 0.11-1; libvita2d 0.0.0.r188.ga8f15ab-1.
- zlib 1.4-1; zstd 1.5.7-1; libpng 1.6.59-1.
- libjpeg-turbo 3.2.1-1; FreeType 2.15.0-1; bzip2 1.0.8-1.
- Jansson 2.15.1, SHA-pinned source, built without PIC. The packaged Jansson
  library forces PIC and triggers unsupported `R_ARM_BASE_PREL` relocations.

VitaSDK's nightly repository moves. Install the listed packages into a
matching SDK (`vdpm refresh nightly`, then
`vdpm install curl-mbedtls taihen libvita2d`); inspect installed versions
instead of assuming a future nightly is identical. No Sony SDK files,
resource compiler, system fonts, CA bundle or proprietary PAF libraries
are bundled in the VPK.

The build script verifies the VPK's ZIP CRCs, SELF headers, SFO identity,
version, referenced LiveArea files and license notices. This is a structural
test, not a runtime emulator. Host tests use the host's libcurl backend;
Vita's Mbed TLS handshake is unverified until tested on a device.

## Physical-device test checklist (not yet run)

1. Back up important data. Install the alpha using VitaShell on a homebrew-
   enabled Vita with taiHEN injection available. Record firmware and plugins.
2. Launch without enabling Shell mode. Confirm the UI, font, controller,
   source switching and error reporting work. Do not proceed after a crash.
3. With Wi-Fi and a correct clock, refresh CBPS; verify names and a known
   VPK's URL. Check VitaDB separately. An empty upstream `[]` must show an
   error without deleting an existing cache/list.
4. Read the Shell warning, enable once, and require an ONLINE heartbeat.
   Record any hex load error. Reboot if the helper loads without becoming
   ready; do not repeatedly inject while diagnosing it.
5. Queue a small, known open-source VPK. Observe real byte progress, exit
   HB Store, reopen it and check completion. Compare the file's hash with the
   upstream release before manually installing through VitaShell.
6. Cancel a transfer. Verify CANCELLED and that `.part` is removed. Test a
   missing URL, offline Wi-Fi and TLS failure: none may say SAVED.
7. Reboot during a transfer. Re-enable the helper, verify restart from zero
   and validate the resulting file. Check Shell stability, idle memory and
   suspend/resume independently. No sleep-mode guarantee is made.
8. Reboot before uninstalling/updating. Report hardware results before
   treating this alpha as a release or enabling the helper by default.
